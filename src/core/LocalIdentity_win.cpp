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

#include "LocalIdentity.h"
#include "WindowsAccountFacts.h"

#include <QHostInfo>
#include <QProcessEnvironment>

#include <windows.h>
#include <lm.h>
#define SECURITY_WIN32
#include <security.h>

#include <iterator>

namespace
{

/** @brief The signed-in user's name in one of Windows' formats; empty off a domain, with its controller out of reach, or where the domain has none. */
QString nameAs( EXTENDED_NAME_FORMAT format )
{
  wchar_t name[ 512 ];
  ULONG size = static_cast<ULONG>( std::size( name ) );
  if( !GetUserNameExW( format, name, &size ) )
    return QString();
  return QString::fromWCharArray( name ).trimmed();
}

}

namespace LocalIdentity
{

DirectoryNames directoryNames()
{
  DirectoryNames names;
  names.displayName = nameAs( NameDisplay );
  if( !names.displayName.isEmpty() )
    return names; // the other two only stand in for it, and each question may wait
  names.givenName = nameAs( NameGivenName );
  names.surname = nameAs( NameSurname );
  return names;
}

OsAccountInfo detectOsAccount()
{
  WindowsAccountFacts facts;
  facts.environmentUser = QProcessEnvironment::systemEnvironment().value( QStringLiteral( "USERNAME" ) );
  facts.dnsDomain = QHostInfo::localDomainName();
  facts.hostName = QHostInfo::localHostName();

  LPWSTR join_name = nullptr;
  NETSETUP_JOIN_STATUS join_status = NetSetupUnknownStatus;
  if( NetGetJoinInformation( nullptr, &join_name, &join_status ) == NERR_Success && join_name )
  {
    facts.joinedToDomain = join_status == NetSetupDomainName;
    facts.joinName = QString::fromWCharArray( join_name );
    NetApiBufferFree( join_name );
  }

  wchar_t sam_compatible_name[ 512 ];
  ULONG sam_compatible_size = static_cast<ULONG>( std::size( sam_compatible_name ) );
  if( GetUserNameExW( NameSamCompatible, sam_compatible_name, &sam_compatible_size ) )
    facts.samCompatibleName = QString::fromWCharArray( sam_compatible_name );

  return accountFromWindowsFacts( facts );
}

} // namespace LocalIdentity
