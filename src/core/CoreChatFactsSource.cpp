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

#include "CoreChatFactsSource.h"
#include "Core.h"

CoreChatFactsSource::CoreChatFactsSource( const Core& core ) noexcept
 : m_core( core )
{
}

User CoreChatFactsSource::localUser() const
{
  return m_core.userManager().localUser();
}

User CoreChatFactsSource::findUser( VNumber user_id ) const
{
  return m_core.userManager().findUser( user_id );
}

Group CoreChatFactsSource::findGroup( VNumber group_id ) const
{
  return m_core.groupManager().findGroup( group_id );
}

UserList CoreChatFactsSource::remoteUsers() const
{
  return m_core.userManager().remoteUsers();
}

bool CoreChatFactsSource::isLegacyPeer( VNumber user_id ) const
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  return m_core.isLegacyPeer( user_id );
#else
  Q_UNUSED( user_id );
  return false; // no bridge, no peer reached through it
#endif
}
