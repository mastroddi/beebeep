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

#include "ConsoleFileRoot.h"

#include <QDir>
#include <QFile>

#include <windows.h>
#include <io.h>

#include <vector>

namespace
{

constexpr QLatin1StringView c_uncPrefix( "\\\\?\\UNC\\" ); /**< A final path on a network share: \\?\UNC\host\share\... */
constexpr QLatin1StringView c_longPathPrefix( "\\\\?\\" ); /**< A final path on a drive: \\?\C:\... */

/** @brief The final path of the object behind handle (GetFinalPathNameByHandleW), `\\?\` (or `\\?\UNC\` for `\\`) dropped and `/` separators; empty on any failure. */
QString finalPathOf( HANDLE handle )
{
  std::vector<wchar_t> buffer( MAX_PATH + 1 );
  DWORD length = GetFinalPathNameByHandleW( handle, buffer.data(), static_cast<DWORD>( buffer.size() ), FILE_NAME_NORMALIZED | VOLUME_NAME_DOS );
  if( length >= buffer.size() ) // too small: the length asked for counts the terminating zero
  {
    buffer.resize( length );
    length = GetFinalPathNameByHandleW( handle, buffer.data(), static_cast<DWORD>( buffer.size() ), FILE_NAME_NORMALIZED | VOLUME_NAME_DOS );
  }
  // 0 also for a volume with no drive letter (a folder mount point): refused rather than named another way.
  if( length == 0 || length >= buffer.size() )
    return QString();

  QString path = QString::fromWCharArray( buffer.data(), static_cast<qsizetype>( length ) );
  if( path.startsWith( c_uncPrefix ) )
    path = QLatin1String( "\\\\" ) + path.mid( c_uncPrefix.size() );
  else if( path.startsWith( c_longPathPrefix ) )
    path = path.mid( c_longPathPrefix.size() );
  // **Deliberately not QDir::fromNativeSeparators()**: it drops these prefixes too, but without saying so in its
  // contract -- the plain path is this function's own work, and a test of it sees this code alone.
  return path.replace( QLatin1Char( '\\' ), QLatin1Char( '/' ) );
}

/**
 * @brief Every name of the file at final_path (finalPathOf()'s spelling, on a drive), each in that spelling; false when they cannot all be listed.
 *
 * FindFirstFileNameW() answers each name from the volume's root, without
 * the drive, so only a drive letter's volume can be spelled back: on a
 * share a file with more than one name is refused.
 */
bool namesOf( const QString& final_path, QStringList* names )
{
  if( final_path.size() < 3 || final_path.at( 1 ) != QLatin1Char( ':' ) || final_path.at( 2 ) != QLatin1Char( '/' ) )
    return false;
  const QString volume = final_path.left( 2 );
  const QString long_path = c_longPathPrefix + QDir::toNativeSeparators( final_path );

  std::vector<wchar_t> buffer( MAX_PATH + 1 );
  DWORD length = static_cast<DWORD>( buffer.size() );
  HANDLE find = FindFirstFileNameW( reinterpret_cast<const wchar_t*>( long_path.utf16() ), 0, &length, buffer.data() );
  if( find == INVALID_HANDLE_VALUE && GetLastError() == ERROR_MORE_DATA ) // length is now the size asked for
  {
    buffer.resize( length );
    length = static_cast<DWORD>( buffer.size() );
    find = FindFirstFileNameW( reinterpret_cast<const wchar_t*>( long_path.utf16() ), 0, &length, buffer.data() );
  }
  if( find == INVALID_HANDLE_VALUE )
    return false;

  // ERROR_SUCCESS with the next name in buffer, ERROR_HANDLE_EOF after the last, any other error: not listed.
  const auto next_name = [ &buffer, find ]() -> DWORD
  {
    DWORD next_length = static_cast<DWORD>( buffer.size() );
    if( FindNextFileNameW( find, &next_length, buffer.data() ) )
      return ERROR_SUCCESS;
    if( GetLastError() != ERROR_MORE_DATA )
      return GetLastError();
    buffer.resize( next_length );
    next_length = static_cast<DWORD>( buffer.size() );
    return FindNextFileNameW( find, &next_length, buffer.data() ) ? ERROR_SUCCESS : GetLastError();
  };

  DWORD status = ERROR_SUCCESS;
  do
    names->append( volume + QString::fromWCharArray( buffer.data() ).replace( QLatin1Char( '\\' ), QLatin1Char( '/' ) ) );
  while( ( status = next_name() ) == ERROR_SUCCESS );
  FindClose( find );
  return status == ERROR_HANDLE_EOF;
}

} // anonymous namespace

QString ConsoleFileRoot::realPath( const QString& absolute_path )
{
  // Folders too (a root, the nearest existing ancestor of a data folder): FILE_FLAG_BACKUP_SEMANTICS opens a directory,
  // and asking for its attributes only needs no read access to its contents.
  const QString native_path = QDir::toNativeSeparators( absolute_path );
  const HANDLE handle = CreateFileW( reinterpret_cast<const wchar_t*>( native_path.utf16() ), FILE_READ_ATTRIBUTES,
                                     FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                     FILE_FLAG_BACKUP_SEMANTICS, nullptr );
  if( handle == INVALID_HANDLE_VALUE )
    return QString();
  const QString path = finalPathOf( handle );
  CloseHandle( handle );
  return path;
}

QString ConsoleFileRoot::realPathOfRegularFile( const QString& absolute_path, QStringList* all_names )
{
  if( all_names )
    all_names->clear();
  QFile file( absolute_path );
  if( !file.open( QIODevice::ReadOnly ) )
    return QString();

  // QFile's own handle: QFile::handle() is a C runtime descriptor over it.
  const HANDLE handle = reinterpret_cast<HANDLE>( _get_osfhandle( file.handle() ) );
  if( handle == INVALID_HANDLE_VALUE || GetFileType( handle ) != FILE_TYPE_DISK )
    return QString(); // a device (NUL, a COM port) or a pipe
  BY_HANDLE_FILE_INFORMATION file_information{};
  if( !GetFileInformationByHandle( handle, &file_information ) || ( file_information.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) != 0 )
    return QString();
  const QString final_path = finalPathOf( handle );
  // A hard link: NTFS keeps every name of the file, and the caller judges each -- a caller that takes none cannot.
  if( final_path.isEmpty() || file_information.nNumberOfLinks <= 1 )
    return final_path;
  if( all_names && namesOf( final_path, all_names ) )
    return final_path;
  if( all_names )
    all_names->clear();
  return QString();
}
