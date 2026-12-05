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


#include "WindowsAccessJudge.h"

#include <windows.h>
#include <sddl.h>

namespace
{

// NT SERVICE\TrustedInstaller: owns the system's own files.
constexpr wchar_t c_trustedInstallerSid[] = L"S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464";

constexpr ACCESS_MASK c_writeRights = FILE_WRITE_DATA | FILE_APPEND_DATA | FILE_WRITE_EA | FILE_WRITE_ATTRIBUTES | DELETE
                                      | FILE_DELETE_CHILD | WRITE_DAC | WRITE_OWNER | GENERIC_WRITE | GENERIC_ALL | MAXIMUM_ALLOWED;

/** @brief An SID built from its text, freed with the object; null when the text is not an SID. */
class SidFromText
{
public:
  explicit SidFromText( const wchar_t* text )
  {
    if( !ConvertStringSidToSidW( text, &mp_sid ) )
      mp_sid = nullptr;
  }
  ~SidFromText()
  {
    if( mp_sid != nullptr )
      LocalFree( mp_sid );
  }
  SidFromText( const SidFromText& ) = delete;
  SidFromText& operator=( const SidFromText& ) = delete;

  [[nodiscard]] PSID sid() const noexcept { return mp_sid; }

private:
  PSID mp_sid = nullptr;
};

bool isMachineSid( PSID sid )
{
  const SidFromText trusted_installer( c_trustedInstallerSid );
  return IsWellKnownSid( sid, WinLocalSystemSid ) || IsWellKnownSid( sid, WinBuiltinAdministratorsSid )
         || ( trusted_installer.sid() != nullptr && EqualSid( sid, trusted_installer.sid() ) );
}

bool isOurSid( PSID sid, PSID user )
{
  return ( user != nullptr && EqualSid( sid, user ) ) || isMachineSid( sid );
}

} // anonymous namespace

namespace WindowsAccessJudge
{

bool isOurOwner( const QString& owner_sid, const QString& user_sid )
{
  const SidFromText owner( reinterpret_cast<const wchar_t*>( owner_sid.utf16() ) );
  const SidFromText user( reinterpret_cast<const wchar_t*>( user_sid.utf16() ) );
  return owner.sid() != nullptr && isOurSid( owner.sid(), user.sid() );
}

bool isOnlyOurs( const QString& descriptor_sddl, const QString& user_sid )
{
  const SidFromText user( reinterpret_cast<const wchar_t*>( user_sid.utf16() ) );
  if( user.sid() == nullptr )
    return false;
  PSECURITY_DESCRIPTOR descriptor = nullptr;
  if( !ConvertStringSecurityDescriptorToSecurityDescriptorW( reinterpret_cast<LPCWSTR>( descriptor_sddl.utf16() ), SDDL_REVISION_1, &descriptor, nullptr ) )
    return false;

  bool only_ours = false;
  PSID owner = nullptr;
  BOOL owner_defaulted = FALSE;
  BOOL dacl_present = FALSE;
  BOOL dacl_defaulted = FALSE;
  PACL dacl = nullptr;
  if( GetSecurityDescriptorOwner( descriptor, &owner, &owner_defaulted ) && owner != nullptr && isOurSid( owner, user.sid() )
      && GetSecurityDescriptorDacl( descriptor, &dacl_present, &dacl, &dacl_defaulted ) && dacl_present && dacl != nullptr )
  {
    only_ours = true;
    for( DWORD index = 0; only_ours && index < dacl->AceCount; ++index )
    {
      LPVOID ace = nullptr;
      if( !GetAce( dacl, index, &ace ) )
      {
        only_ours = false;
        break;
      }
      const auto* header = static_cast<const ACE_HEADER*>( ace );
      if( ( header->AceFlags & INHERIT_ONLY_ACE ) != 0 )
        continue; // for the children only: each is judged on its own list
      if( header->AceType == ACCESS_DENIED_ACE_TYPE || header->AceType == ACCESS_DENIED_CALLBACK_ACE_TYPE )
        continue; // never trusted to cancel an allow
      if( header->AceType != ACCESS_ALLOWED_ACE_TYPE && header->AceType != ACCESS_ALLOWED_CALLBACK_ACE_TYPE )
      {
        only_ours = false; // a kind of entry not read here: not judged as harmless
        break;
      }
      // ACCESS_ALLOWED_CALLBACK_ACE shares ACCESS_ALLOWED_ACE's layout up to the SID.
      const auto* allowed = static_cast<const ACCESS_ALLOWED_ACE*>( ace );
      PSID sid = const_cast<DWORD*>( &allowed->SidStart );
      if( ( allowed->Mask & c_writeRights ) != 0 && !isOurSid( sid, user.sid() ) && !IsWellKnownSid( sid, WinCreatorOwnerRightsSid ) )
        only_ours = false;
    }
  }
  LocalFree( descriptor );
  return only_ours;
}

} // namespace WindowsAccessJudge
