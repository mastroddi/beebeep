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

#include "CoreStateChatFactsSource.h"
#include "CoreState.h"

CoreStateChatFactsSource::CoreStateChatFactsSource( const CoreState& state ) noexcept
 : m_state( state )
{
}

User CoreStateChatFactsSource::localUser() const
{
  return m_state.users().localUser();
}

User CoreStateChatFactsSource::findUser( VNumber user_id ) const
{
  return m_state.users().findUser( user_id );
}

Group CoreStateChatFactsSource::findGroup( VNumber group_id ) const
{
  return m_state.users().findGroup( group_id );
}

UserList CoreStateChatFactsSource::remoteUsers() const
{
  return m_state.users().remoteUsers();
}

bool CoreStateChatFactsSource::isLegacyPeer( VNumber user_id ) const
{
  return m_state.users().facts( user_id ).legacy;
}
