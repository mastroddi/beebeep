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


#include "EchoTestPlugin.h"
#include "EchoTestPluginSession.h"

const QString EchoTestPlugin::c_pluginId = QStringLiteral( "net.beebeep.test.echo" );
const QString EchoTestPlugin::c_correspondenceMode = QStringLiteral( "correspondence" );
const QString EchoTestPlugin::c_liveMode = QStringLiteral( "live" );
const QString EchoTestPlugin::c_ringingMode = QStringLiteral( "ring" );
const QString EchoTestPlugin::c_screenMode = QStringLiteral( "screen" );
const QString EchoTestPlugin::c_screenOption = QStringLiteral( "boost" );
const QString EchoTestPlugin::c_screenHoldOption = QStringLiteral( "hold" );
const QString EchoTestPlugin::c_soloMode = QStringLiteral( "alone" );

EchoTestPlugin::EchoTestPlugin()
{
  m_manifest.id = c_pluginId;
  m_manifest.version = 1;
  m_manifest.name = QStringLiteral( "Echo (test)" );
  m_manifest.category = PluginManifest::Category::Utility;

  PluginMode correspondence;
  correspondence.id = c_correspondenceMode;
  correspondence.name = QStringLiteral( "Correspondence" );
  correspondence.pace = PluginMode::Pace::Correspondence;
  correspondence.minPlayers = 2;
  correspondence.maxPlayers = 2;
  correspondence.requiredPath = PluginMode::PathClass::Bluetooth;
  correspondence.persistent = true;
  m_manifest.modes.append( correspondence );

  PluginMode live;
  live.id = c_liveMode;
  live.name = QStringLiteral( "Live" );
  live.pace = PluginMode::Pace::LiveTurnBased;
  live.minPlayers = 2;
  live.maxPlayers = 4;
  live.requiredPath = PluginMode::PathClass::Relay;
  live.persistent = false;
  live.needsLiveChannel = true; // the mode the live-channel probe runs in: live_channel_probe
  m_manifest.modes.append( live );

  // A call's shape with no audio: what the host does for a mode that rings
  // (the pager, the missed line, the expiry of its own), proven without a
  // call plugin.
  PluginMode ringing;
  ringing.id = c_ringingMode;
  ringing.name = QStringLiteral( "Ring" );
  ringing.pace = PluginMode::Pace::RealTime;
  ringing.minPlayers = 2;
  ringing.maxPlayers = 2;
  ringing.requiredPath = PluginMode::PathClass::Direct;
  ringing.persistent = false;
  ringing.needsLiveChannel = true;
  ringing.rings = true;
  ringing.headerAction = true;
  ringing.iconName = QStringLiteral( "phone" );
  ringing.needsMicrophone = true;
  m_manifest.modes.append( ringing );

  // A screen share's shape with no screen: what the host does for a mode
  // that captures the screen (the confirmation, the sharing bar and its
  // Stop, the rc switch), proven without the screen sharing plugin.
  PluginMode screen;
  screen.id = c_screenMode;
  screen.name = QStringLiteral( "Screen" );
  screen.pace = PluginMode::Pace::RealTime;
  screen.minPlayers = 2;
  screen.maxPlayers = 2;
  screen.requiredPath = PluginMode::PathClass::Direct;
  screen.persistent = false;
  screen.capturesScreen = true;
  screen.sessionOptions.append( PluginSessionOption{ c_screenOption, QStringLiteral( "Boost" ), QStringLiteral( "A switch on the sharing bar, remembered and nothing else." ) } );
  screen.sessionOptions.append( PluginSessionOption{ c_screenHoldOption, QStringLiteral( "Hold" ), QStringLiteral( "A switch whose state the bar's sentence names." ), QStringLiteral( "held" ) } );
  m_manifest.modes.append( screen );

  // A game for one's shape: played alone, nothing on the wire, started
  // from Apps and never from a chat -- proven without a game bundle.
  PluginMode solo;
  solo.id = c_soloMode;
  solo.name = QStringLiteral( "Alone" );
  solo.pace = PluginMode::Pace::LiveTurnBased;
  solo.minPlayers = 1;
  solo.maxPlayers = 1;
  m_manifest.modes.append( solo );
}

PluginManifest EchoTestPlugin::manifest() const
{
  return m_manifest;
}

PluginSessionInterface* EchoTestPlugin::createSession( const QUuid& session_id, const QString& mode_id, PluginHostInterface* host )
{
  Q_UNUSED( session_id )
  if( m_manifest.mode( mode_id ).id.isEmpty() || host == nullptr )
    return nullptr;
  // The ringing mode stands for a call: it has a mute, a flag the tests and the scenarios read.
  return new EchoTestPluginSession( host, m_manifest.mode( mode_id ).needsLiveChannel, m_manifest.mode( mode_id ).rings );
}
