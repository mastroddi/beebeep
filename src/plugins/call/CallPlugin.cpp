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

#include "CallPlugin.h"
#include "CallConfig.h"
#include "CallSession.h"
#include "PluginHostInterface.h"

const QString CallPlugin::c_pluginId = QStringLiteral( "net.beebeep.call" );
const QString CallPlugin::c_voiceMode = QStringLiteral( "voice" );

CallPlugin::CallPlugin()
{
  m_manifest.id = c_pluginId;
  m_manifest.version = 1;
  // The names are the interface's words, never a log's: translated here, as
  // every plugin's manifest is, by the translator BeeBEEP installed first.
  m_manifest.name = tr( "Call" );
  m_manifest.category = PluginManifest::Category::Communication;
  m_manifest.sessionScreenInOwnWindow = true;
  m_manifest.sessionScreenUrl = QStringLiteral( "qrc:/plugins/call/CallSessionScreen.qml" );

  PluginMode voice;
  voice.id = c_voiceMode;
  //: The call's name: the call screen's title, its notification ("Voice call in progress"), the ring.
  voice.name = tr( "Voice call" );
  voice.pace = PluginMode::Pace::RealTime;
  voice.minPlayers = 2;
  voice.maxPlayers = 2;
  // Over a direct link duplex, over Bluetooth one hop push-to-talk (SmartCallTalkMode); never through a relay: continuous
  // voice through another user's device waits for a cap on relayed traffic.
  voice.requiredPath = PluginMode::PathClass::Bluetooth;
  voice.relayAllowed = false;
  voice.persistent = false;
  voice.needsLiveChannel = true;
  voice.rings = true;
  voice.headerAction = true;
  voice.iconName = QStringLiteral( "phone" );
  voice.needsMicrophone = true;
  m_manifest.modes.append( voice );
}

PluginManifest CallPlugin::manifest() const
{
  return m_manifest;
}

PluginSessionInterface* CallPlugin::createSession( const QUuid&, const QString& mode_id, PluginHostInterface* host )
{
  if( host == nullptr || mode_id != c_voiceMode )
    return nullptr;
  const CallConfig config = CallConfig::fromSettings( [host]( const QString& key, const QVariant& default_value ) {
    return host->setting( key, default_value );
  } );
  return new CallSession( host, config );
}
