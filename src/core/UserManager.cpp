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

#include "UserManager.h"
#include <algorithm>
#include <ranges>


void UserManager::setUser( const User& u )
{
  if( !u.isValid() )
    return;

  if( u.isLocal() )
    setLocalUser( u );
  else
    m_remoteUsers.set( u );
}

User UserManager::findUserByUuid( const QUuid& uuid ) const
{
  if( uuid.isNull() )
    return User();

  if( m_localUser.privateUuid() == uuid )
    return m_localUser;

  for( const User& u : m_remoteUsers ) // never a copy of the whole list: called once per user by some callers
  {
    if( u.privateUuid() == uuid )
      return u;
  }

  return User();
}

User UserManager::findUserByNetworkAddress( const NetworkAddress& net_addr ) const
{
  if( !net_addr.isHostAddressValid() || !net_addr.isHostPortValid() )
    return User();

  if( m_localUser.networkAddress() == net_addr )
    return m_localUser;

  for( const User& u : m_remoteUsers.toList() )
  {
    if( u.networkAddress() == net_addr )
      return u;
  }

  return User();
}

UserList UserManager::helpers() const
{
  UserList list;
  auto helperViews = m_remoteUsers
                   | std::views::filter( []( const User& u ) { return u.isHelper(); } );

  for ( const User& u : helperViews )
  {
    list.set( u );
  }
  return list;
}

int UserManager::countOnlineUsers() const
{
  return static_cast<int>( std::ranges::count_if( m_remoteUsers, []( const User& u ) { return u.status() == User::Online; } ) );
}
