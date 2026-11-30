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


#include "CorePublisher.h"
#include "Core.h"
#include "CoreStatePlugins.h"
#include "Log.h"
#include "PluginHost.h"

void CorePublisher::trackPlugins()
{
  // A record kept, changed or forgotten, a plugin loaded or gone, a
  // session's run, mute or switches, a participant's presence (whether the
  // inviter may start), a loader's notice: the domain is copied again,
  // whole, at the turn's end.
  const auto changed = [ this ]() { noteDirty( Domain::Plugins ); };
  const PluginHost* host = &m_core.pluginHost();
  connect( host, &PluginHost::recordChanged, this, changed, Qt::DirectConnection );
  connect( host, &PluginHost::registryChanged, this, changed, Qt::DirectConnection );
  connect( host, &PluginHost::sessionStarted, this, changed, Qt::DirectConnection );
  connect( host, &PluginHost::sessionEnded, this, changed, Qt::DirectConnection );
  connect( host, &PluginHost::sessionSuspended, this, changed, Qt::DirectConnection );
  connect( host, &PluginHost::invitingStarted, this, changed, Qt::DirectConnection );
  connect( host, &PluginHost::inviteReceived, this, changed, Qt::DirectConnection );
  connect( host, &PluginHost::inviteAnswered, this, changed, Qt::DirectConnection );
  connect( host, &PluginHost::participantPresenceChanged, this, changed, Qt::DirectConnection );
  connect( host, &PluginHost::sessionMutedChanged, this, changed, Qt::DirectConnection );
  connect( host, &PluginHost::sessionOptionChanged, this, changed, Qt::DirectConnection );
  connect( host, &PluginHost::loadNoticeAdded, this, changed, Qt::DirectConnection );
  connect( host, &PluginHost::loadNoticesRemoved, this, changed, Qt::DirectConnection );
  // A state object's NOTIFY may fire thirty times a second (a share's frames): it is only noted here, and read once
  // at the turn's end; a NOTIFY that changed no mirrored value publishes nothing.
  // Noted even with nobody attached: a watch tells once until it is read, and the attach reads it.
  connect( host, &PluginHost::sessionStateMaybeChanged, this, [ this ]()
  {
    m_pluginStatesUnread = true;
    if( !m_receive )
      return;
    m_idle.store( false, std::memory_order_release );
    armTurnEnd();
  }, Qt::DirectConnection );
}

void CorePublisher::readPluginStates()
{
  if( !m_pluginStatesUnread )
    return;
  m_pluginStatesUnread = false;
  if( m_core.pluginHost().refreshSessionStates() )
    m_dirty[ static_cast<std::size_t>( Domain::Plugins ) ] = true;
}

void CorePublisher::rebuildPlugins( CoreState& state ) const
{
  state.m_plugins = CoreStatePlugins::fromCore( m_core );
}

void CorePublisher::verifyPlugins( const CoreState& state ) const
{
  const QStringList differences = state.m_plugins.differences( CoreStatePlugins::fromCore( m_core ) );
  if( !differences.isEmpty() )
    qCWarning( lcCore ) << qPrintable( objectName() ) << "plugins changed with no signal, the published copy differs from a whole rebuild:"
                        << qPrintable( differences.join( QStringLiteral( ", " ) ) );
}
