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

#include "PendingUserSaves.h"

#include <QMutexLocker>

quint64 PendingUserSaves::offer( const User& user )
{
  QMutexLocker locker( &m_mutex );
  const auto it = m_pending.find( user.id() );
  if( it != m_pending.end() )
  {
    it->user = user;
    return 0;
  }

  m_pending.insert( user.id(), { user, ++m_lastTicket } );
  return m_lastTicket;
}

std::optional<User> PendingUserSaves::take( VNumber user_id, quint64 ticket )
{
  QMutexLocker locker( &m_mutex );
  const auto it = m_pending.find( user_id );
  if( it == m_pending.end() || it->ticket != ticket )
    return std::nullopt;

  User user = std::move( it->user );
  m_pending.erase( it );
  return user;
}

void PendingUserSaves::drop( VNumber user_id )
{
  QMutexLocker locker( &m_mutex );
  m_pending.remove( user_id );
}

int PendingUserSaves::size() const
{
  QMutexLocker locker( &m_mutex );
  return static_cast<int>( m_pending.size() );
}
