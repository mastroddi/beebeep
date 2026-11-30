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


#include "SamplePlugin.h"
#include "SamplePluginSession.h"

SamplePlugin::SamplePlugin()
{
  // The id, version and category must be what manifest.json says: the loader checks all three before and after instantiating.
  m_manifest.id = QStringLiteral( "net.beebeep.sample" );
  m_manifest.version = 1;
  m_manifest.name = tr( "Sample" );
  m_manifest.category = PluginManifest::Category::Utility;
  // The session's screen, in this library's own resources: a screen in the stack, not a window.
  m_manifest.sessionScreenUrl = QStringLiteral( "qrc:/plugins/sample/SampleSessionScreen.qml" );

  PluginMode echo;
  echo.id = QStringLiteral( "echo" );
  echo.name = tr( "Echo" );
  echo.pace = PluginMode::Pace::Correspondence;
  echo.minPlayers = 2;
  echo.maxPlayers = 2;
  echo.requiredPath = PluginMode::PathClass::Bluetooth;
  echo.persistent = true;
  m_manifest.modes.append( echo );

  PluginMode live;
  live.id = QStringLiteral( "live" );
  live.name = tr( "Live echo" );
  live.pace = PluginMode::Pace::LiveTurnBased;
  live.minPlayers = 2;
  live.maxPlayers = 4;
  live.requiredPath = PluginMode::PathClass::Relay;
  live.persistent = false;
  m_manifest.modes.append( live );
}

PluginManifest SamplePlugin::manifest() const
{
  return m_manifest;
}

PluginSessionInterface* SamplePlugin::createSession( const QUuid& session_id, const QString& mode_id, PluginHostInterface* host )
{
  Q_UNUSED( session_id )
  if( m_manifest.mode( mode_id ).id.isEmpty() || host == nullptr )
    return nullptr;
  return new SamplePluginSession( host );
}
