//////////////////////////////////////////////////////////////////////
//
// BeeBEEP
//
// Peer-to-peer (P2P) secure messenger for mobile and desktop platforms.
//
// Copyright (C) 2010-2026 Marco Mastroddi
// SPDX-License-Identifier: GPL-3.0-only
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License version 3 as
// published by the Free Software Foundation.
//
// This program is distributed in the hope that it will be useful, but
// WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
// General Public License for more details. You should have received a
// copy of it along with this program (LICENSE); if not, see
// <https://www.gnu.org/licenses/>.
//
// Author: Marco Mastroddi <https://www.marcomastroddi.com>
//
//////////////////////////////////////////////////////////////////////


#include "PrivateFolder.h"
#include "Log.h"
#include "LogText.h"
#include "WindowsAccessJudge.h"
#include "WindowsUserSid.h"

#include <QDir>
#include <QFileInfo>

#include <array>
#include <string>

#include <windows.h>
#include <aclapi.h>
#include <sddl.h>

namespace
{

/** @brief Whether folder is the person's profile or inside it, which Windows keeps private to them. */
bool isInsideProfile( const QString& folder )
{
  const QString profile = QDir::cleanPath( QDir::homePath() );
  const QString path = QDir::cleanPath( QFileInfo( folder ).absoluteFilePath() );
  return !profile.isEmpty()
         && ( path.compare( profile, Qt::CaseInsensitive ) == 0 || path.startsWith( profile + QLatin1Char( '/' ), Qt::CaseInsensitive ) );
}

/** @brief The root of the volume holding native_path, a drive's or a share's; empty when Windows does not say. */
std::wstring volumeRoot( const std::wstring& native_path )
{
  std::array<wchar_t, MAX_PATH + 1> volume{};
  if( !GetVolumePathNameW( native_path.c_str(), volume.data(), static_cast<DWORD>( volume.size() ) ) )
    return std::wstring();
  return std::wstring( volume.data() );
}

/** @brief Whether the volume keeps access lists at all: FAT and exFAT do not. */
bool volumeKeepsAccessLists( const std::wstring& volume_root )
{
  DWORD flags = 0;
  if( volume_root.empty() || !GetVolumeInformationW( volume_root.c_str(), nullptr, 0, nullptr, nullptr, &flags, nullptr, 0 ) )
    return false;
  return ( flags & FILE_PERSISTENT_ACLS ) != 0;
}

/** @brief Whether the volume is another computer's: a UNC path or a mapped network drive. */
bool isRemoteVolume( const std::wstring& native_path, const std::wstring& volume_root )
{
  return native_path.starts_with( L"\\\\" ) || ( !volume_root.empty() && GetDriveTypeW( volume_root.c_str() ) == DRIVE_REMOTE );
}

/** @brief Whether sid stands for many people: Everyone, Users, Authenticated Users, Interactive, Anonymous, a domain's Domain Users. */
bool isBroadSid( PSID sid )
{
  if( IsWellKnownSid( sid, WinWorldSid ) || IsWellKnownSid( sid, WinBuiltinUsersSid ) || IsWellKnownSid( sid, WinAuthenticatedUserSid )
      || IsWellKnownSid( sid, WinInteractiveSid ) || IsWellKnownSid( sid, WinAnonymousSid ) )
    return true;
  // S-1-5-21-<domain>-513: a domain's Domain Users, or a computer's own "None" group every local account is in.
  const PUCHAR count = GetSidSubAuthorityCount( sid );
  return count != nullptr && *count >= 1 && *GetSidSubAuthority( sid, *count - 1 ) == DOMAIN_GROUP_RID_USERS;
}

/**
 * @brief Judges native_path by reading its access list: private unless it lets many people read or write.
 *
 * No list at all (a null DACL) is everyone's full control. An entry for
 * the folder's children only counts too: what is inside is the data.
 */
bool noBroadAccess( const std::wstring& native_path, const QString& folder )
{
  PACL dacl = nullptr;
  PSECURITY_DESCRIPTOR descriptor = nullptr;
  if( GetNamedSecurityInfoW( native_path.c_str(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, &dacl, nullptr, &descriptor )
      != ERROR_SUCCESS )
  {
    qCWarning( lcApp ) << "PrivateFolder: the access list of" << qPrintable( LogText::ownPath( folder ) ) << "cannot be read";
    return false;
  }
  constexpr ACCESS_MASK c_readOrWrite = FILE_READ_DATA | FILE_WRITE_DATA | FILE_APPEND_DATA | GENERIC_READ | GENERIC_WRITE | GENERIC_ALL
                                        | MAXIMUM_ALLOWED;
  bool broad = ( dacl == nullptr );
  for( DWORD index = 0; !broad && dacl != nullptr && index < dacl->AceCount; ++index )
  {
    LPVOID ace = nullptr;
    if( !GetAce( dacl, index, &ace ) )
      continue;
    const auto* header = static_cast<const ACE_HEADER*>( ace );
    if( header->AceType != ACCESS_ALLOWED_ACE_TYPE )
      continue;
    const auto* allowed = static_cast<const ACCESS_ALLOWED_ACE*>( ace );
    broad = ( allowed->Mask & c_readOrWrite ) != 0 && isBroadSid( const_cast<DWORD*>( &allowed->SidStart ) );
  }
  LocalFree( descriptor );
  if( broad )
    qCWarning( lcApp ) << "PrivateFolder: the access list of" << qPrintable( LogText::ownPath( folder ) ) << "lets many people of the computer or the network read or write it";
  return !broad;
}

/** @brief The access list of native_path in SDDL form; empty when Windows does not say. */
QString daclText( const std::wstring& native_path )
{
  PSECURITY_DESCRIPTOR descriptor = nullptr;
  if( GetNamedSecurityInfoW( native_path.c_str(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, nullptr, nullptr, &descriptor )
      != ERROR_SUCCESS )
    return QString();
  LPWSTR text = nullptr;
  QString result;
  if( ConvertSecurityDescriptorToStringSecurityDescriptorW( descriptor, SDDL_REVISION_1, DACL_SECURITY_INFORMATION, &text, nullptr ) )
  {
    result = QString::fromWCharArray( text );
    LocalFree( text );
  }
  LocalFree( descriptor );
  return result;
}

/**
 * @brief The one place an access list is written: the person, the system and the administrators, full control, inherited, protected.
 *
 * **Deliberately compared first**: writing a folder's list walks
 * everything inside it to pass the inheritance on, so a folder already
 * holding this list is left alone. Never on a share: there the list is
 * only read and judged (noBroadAccess()).
 */
bool applyPrivateList( const QString& folder )
{
  const std::wstring native_path = QDir::toNativeSeparators( QFileInfo( folder ).absoluteFilePath() ).toStdWString();
  const std::wstring volume_root = volumeRoot( native_path );
  if( !volumeKeepsAccessLists( volume_root ) )
  {
    qCWarning( lcApp ) << "PrivateFolder:" << qPrintable( LogText::ownPath( folder ) ) << "is on a volume without access lists (FAT, exFAT): it cannot be made private";
    return false;
  }
  // **Deliberately never written on a share**: its list is the server administrator's (a backup account, a domain's
  // administrators inherit through it), and "Administrators" there would be the server's own. Read, and judged.
  if( isRemoteVolume( native_path, volume_root ) )
    return noBroadAccess( native_path, folder );

  const QString user = WindowsUserSid::current();
  if( user.isEmpty() )
  {
    qCWarning( lcApp ) << "PrivateFolder: Windows does not say who this process's user is --" << qPrintable( LogText::ownPath( folder ) ) << "stays as it is";
    return false;
  }
  const QString wanted_text = QStringLiteral( "D:PAI(A;OICI;FA;;;%1)(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)" ).arg( user );
  PSECURITY_DESCRIPTOR wanted = nullptr;
  if( !ConvertStringSecurityDescriptorToSecurityDescriptorW( reinterpret_cast<LPCWSTR>( wanted_text.utf16() ), SDDL_REVISION_1, &wanted, nullptr ) )
  {
    qCWarning( lcApp ) << "PrivateFolder: the access list for" << qPrintable( LogText::ownPath( folder ) ) << "cannot be built (Windows error" << GetLastError() << ")";
    return false;
  }
  // The canonical text of the list wanted, as Windows writes it back: the one to compare with what the folder holds.
  LPWSTR canonical = nullptr;
  QString canonical_text;
  if( ConvertSecurityDescriptorToStringSecurityDescriptorW( wanted, SDDL_REVISION_1, DACL_SECURITY_INFORMATION, &canonical, nullptr ) )
  {
    canonical_text = QString::fromWCharArray( canonical );
    LocalFree( canonical );
  }
  if( !canonical_text.isEmpty() && daclText( native_path ) == canonical_text )
  {
    LocalFree( wanted );
    return true;
  }

  BOOL present = FALSE;
  BOOL defaulted = FALSE;
  PACL dacl = nullptr;
  DWORD result = ERROR_INVALID_SECURITY_DESCR;
  if( GetSecurityDescriptorDacl( wanted, &present, &dacl, &defaulted ) && present )
  {
    result = SetNamedSecurityInfoW( const_cast<LPWSTR>( native_path.c_str() ), SE_FILE_OBJECT,
                                    DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION, nullptr, nullptr, dacl, nullptr );
  }
  LocalFree( wanted );
  if( result != ERROR_SUCCESS )
  {
    qCWarning( lcApp ) << "PrivateFolder: the access list of" << qPrintable( LogText::ownPath( folder ) ) << "cannot be written (Windows error" << result << ")";
    return false;
  }
  // Read back, never trusted. Another spelling of the same list would also be rewritten, and the tree walked, at every start: said here.
  const QString written_text = daclText( native_path );
  if( written_text != canonical_text )
  {
    qCWarning( lcApp ) << "PrivateFolder: the access list of" << qPrintable( LogText::ownPath( folder ) ) << "reads back as" << qPrintable( written_text )
                       << "instead of" << qPrintable( canonical_text ) << "-- judged by what it allows";
    return noBroadAccess( native_path, folder );
  }
  return true;
}

/** @brief The owner and the access list of native_path in SDDL form; empty when Windows does not say. */
QString ownerAndDaclText( const std::wstring& native_path )
{
  constexpr SECURITY_INFORMATION c_parts = OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION;
  PSECURITY_DESCRIPTOR descriptor = nullptr;
  if( GetNamedSecurityInfoW( native_path.c_str(), SE_FILE_OBJECT, c_parts, nullptr, nullptr, nullptr, nullptr, &descriptor ) != ERROR_SUCCESS )
    return QString();
  LPWSTR text = nullptr;
  QString result;
  if( ConvertSecurityDescriptorToStringSecurityDescriptorW( descriptor, SDDL_REVISION_1, c_parts, &text, nullptr ) )
  {
    result = QString::fromWCharArray( text );
    LocalFree( text );
  }
  LocalFree( descriptor );
  return result;
}

/** @brief The owner of native_path as an SID string; empty when Windows does not say. */
QString ownerSidText( const std::wstring& native_path )
{
  PSID owner = nullptr;
  PSECURITY_DESCRIPTOR descriptor = nullptr;
  if( GetNamedSecurityInfoW( native_path.c_str(), SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION, &owner, nullptr, nullptr, nullptr, &descriptor )
      != ERROR_SUCCESS )
    return QString();
  LPWSTR text = nullptr;
  QString result;
  if( owner != nullptr && ConvertSidToStringSidW( owner, &text ) )
  {
    result = QString::fromWCharArray( text );
    LocalFree( text );
  }
  LocalFree( descriptor );
  return result;
}

std::wstring nativePathOf( const QString& path )
{
  return QDir::toNativeSeparators( QFileInfo( path ).absoluteFilePath() ).toStdWString();
}

/** @brief One entry, judged on its own list; a reparse point (a junction, a symbolic link) only where may_be_link. */
bool isEntryOnlyOurs( const QString& path, bool may_be_link, const QString& user )
{
  const std::wstring native_path = nativePathOf( path );
  const DWORD attributes = GetFileAttributesW( native_path.c_str() );
  if( attributes == INVALID_FILE_ATTRIBUTES )
    return false;
  if( !may_be_link && ( attributes & FILE_ATTRIBUTE_REPARSE_POINT ) != 0 )
    return false;
  return WindowsAccessJudge::isOnlyOurs( ownerAndDaclText( native_path ), user );
}

/** @brief isOnlyOurs(): root reached through anything, every entry from it down to path judged on its own list. */
bool walkFromRoot( const QString& path, const QString& root, const QString& user )
{
  if( root.isEmpty() || path.isEmpty() || user.isEmpty() )
    return false;
  const QString root_path = QDir::cleanPath( QFileInfo( root ).absoluteFilePath() );
  const QString full_path = QDir::cleanPath( QFileInfo( path ).absoluteFilePath() );
  const QString relative = QDir( root_path ).relativeFilePath( full_path );
  if( relative.startsWith( QLatin1String( ".." ) ) || QDir::isAbsolutePath( relative ) )
    return false;
  // **Deliberately never a volume without access lists, nor a share**: there nothing says who else may write, or the
  // list names the server's accounts, which cannot be judged here. Code is not loaded from either.
  const std::wstring native_root = nativePathOf( root_path );
  const std::wstring volume_root = volumeRoot( native_root );
  if( !volumeKeepsAccessLists( volume_root ) || isRemoteVolume( native_root, volume_root ) )
    return false;
  if( !isEntryOnlyOurs( root_path, true, user ) )
    return false;
  QString walked = root_path;
  const QStringList parts = relative == QLatin1String( "." ) ? QStringList() : relative.split( QLatin1Char( '/' ), Qt::SkipEmptyParts );
  for( const QString& part : parts )
  {
    walked += QLatin1Char( '/' ) + part;
    if( !isEntryOnlyOurs( walked, false, user ) )
      return false;
  }
  return true;
}

/** @brief Every entry under folder judged on its own list, never a reparse point. */
bool isTreeBelowOnlyOurs( const QString& folder, const QString& user )
{
  const QFileInfoList entries = QDir( folder ).entryInfoList( QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot );
  for( const QFileInfo& entry : entries )
  {
    if( !isEntryOnlyOurs( entry.filePath(), false, user ) )
      return false;
    if( entry.isDir() && !isTreeBelowOnlyOurs( entry.filePath(), user ) )
      return false;
  }
  return true;
}

} // anonymous namespace

namespace PrivateFolder
{

Privacy makeOwn( const QString& folder )
{
  if( folder.isEmpty() || !QDir().mkpath( folder ) )
    return Privacy::NoModes;
  if( !isOurs( folder ) )
    return Privacy::NotOurs; // **Deliberately untouched**: another account's folder is never written, not even its list
  if( isInsideProfile( folder ) )
    return Privacy::Private;
  return applyPrivateList( folder ) ? Privacy::Private : Privacy::NoModes;
}

bool isOurs( const QString& path )
{
  if( path.isEmpty() || !QFileInfo::exists( path ) )
    return false;
  const std::wstring native_path = nativePathOf( path );
  const std::wstring volume_root = volumeRoot( native_path );
  // **Deliberately ours on a volume without owners and on a share**: a stick has no owners (a portable copy starts), and a
  // share's owner is the server's own mapping (a NAS may name "Unix User\x"): its list is judged by makeOwn() instead.
  if( !volumeKeepsAccessLists( volume_root ) || isRemoteVolume( native_path, volume_root ) )
    return true;
  const QString owner = ownerSidText( native_path );
  if( owner.isEmpty() )
  {
    qCWarning( lcApp ) << "PrivateFolder: the owner of" << qPrintable( LogText::ownPath( path ) ) << "cannot be read";
    return false;
  }
  return WindowsAccessJudge::isOurOwner( owner, WindowsUserSid::current() );
}

bool isOnlyOurs( const QString& path, const QString& root )
{
  return walkFromRoot( path, root, WindowsUserSid::current() );
}

bool isTreeOnlyOurs( const QString& folder, const QString& root )
{
  const QString user = WindowsUserSid::current();
  return walkFromRoot( folder, root, user ) && isTreeBelowOnlyOurs( folder, user );
}

bool makeTree( const QString& folder )
{
  // The folder's list is inherited by everything inside it: written once, Windows passes it on.
  return make( folder );
}

bool isOnRemoteVolume( const QString& folder )
{
  if( folder.isEmpty() )
    return false;
  const std::wstring native_path = QDir::toNativeSeparators( QFileInfo( folder ).absoluteFilePath() ).toStdWString();
  return isRemoteVolume( native_path, volumeRoot( native_path ) );
}

} // namespace PrivateFolder
