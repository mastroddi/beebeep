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

#include "UserList.h"
#include <algorithm>


User UserList::find( VNumber user_id ) const
{
  if( user_id != ID_INVALID )
  {
    const auto it = m_users.find( user_id );
    if( it != m_users.cend() )
      return it.value();
  }
  return User();
}

void UserList::set( const UserList& userList )
{
  for( auto it = userList.m_users.cbegin(); it != userList.m_users.cend(); ++it )
    set( it.value() );
}

VNumberSet UserList::toUsersId() const
{
  VNumberSet users_id;
  for( auto it = m_users.cbegin(); it != m_users.cend(); ++it )
    users_id.add( it.key() );
  return users_id;
}

UserList UserList::fromUsersId( const VNumberSet& usersId ) const
{
  UserList subset;
  for( const VNumber userId : usersId )
  {
    const User u = find( userId );
    if( u.isValid() )
      subset.set( u );
  }
  return subset;
}

QList<User> UserList::toList( bool sorted ) const
{
  QList<User> list = m_users.values();
  if( sorted )
    std::ranges::sort( list );
  return list;
}

