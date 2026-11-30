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


#include "ScreenSharePlugin.h"
#include "PluginHostInterface.h"
#include "ScreenShareConfig.h"
#include "ScreenShareGuiPart.h"
#include "ScreenShareSession.h"

const QString ScreenSharePlugin::c_pluginId = QStringLiteral( "net.beebeep.screenshare" );
const QString ScreenSharePlugin::c_screenMode = QStringLiteral( "screen" );

ScreenSharePlugin::ScreenSharePlugin()
{
  m_manifest.id = c_pluginId;
  m_manifest.version = 1;
  m_manifest.name = tr( "Screen sharing" );
  m_manifest.category = PluginManifest::Category::Communication;
  m_manifest.sessionScreenInOwnWindow = true;
  m_manifest.sessionScreenUrl = QStringLiteral( "qrc:/plugins/screenshare/ScreenShareSessionScreen.qml" );

  PluginMode screen;
  screen.id = c_screenMode;
  screen.name = tr( "Screen sharing" );
  screen.pace = PluginMode::Pace::RealTime;
  screen.minPlayers = 2;
  screen.maxPlayers = 2;
  screen.requiredPath = PluginMode::PathClass::Direct;
  screen.persistent = false;
  screen.headerAction = false; // a top-level "Chat options" entry: the header keeps the call alone
  screen.iconName = QStringLiteral( "monitor" );
  screen.capturesScreen = true;
  //: The switch on the sharing bar; on, the screen is sent more often a second, for a film.
  screen.sessionOptions.append( PluginSessionOption{ ScreenShareSession::c_optimizeForVideoOption, tr( "Optimize for video" ),
                                                     tr( "Sends more pictures a second, for a film or an animation. Uses more of the network." ) } );
  PluginSessionOption pause;
  pause.id = ScreenShareSession::c_pauseOption;
  //: The second switch on the sharing bar, beside "Optimize for video": on, the viewer's picture stops and the share stays open. Short: the bar has little room.
  pause.name = tr( "Pause" );
  //: The Pause switch's tooltip and what a screen reader says of it.
  pause.description = tr( "Pause the sharing" );
  //: Added in brackets to the sharing bar's sentence while Pause is on: "You are sharing your screen with Laura (paused)".
  pause.stateWord = tr( "paused" );
  screen.sessionOptions.append( pause );
#if defined( BEEBEEP_SCREENSHARE_VIEWER_ONLY )
  screen.offeredHere = false;
#endif
  m_manifest.modes.append( screen );
}

PluginManifest ScreenSharePlugin::manifest() const
{
  return m_manifest;
}

PluginSessionInterface* ScreenSharePlugin::createSession( const QUuid& session_id, const QString& mode_id, PluginHostInterface* host )
{
  Q_UNUSED( session_id )
  if( host == nullptr || mode_id != c_screenMode )
    return nullptr;
  const ScreenShareConfig config = ScreenShareConfig::fromSettings( [ host ]( const QString& key, const QVariant& default_value ) {
    return host->setting( key, default_value );
  } );
  return new ScreenShareSession( host, config );
}

QObject* ScreenSharePlugin::createGuiPart( const QUuid& session_id, const QString& mode_id, PluginGuiLink* link )
{
  Q_UNUSED( session_id )
  if( link == nullptr || mode_id != c_screenMode )
    return nullptr;
  return new ScreenShareGuiPart( link );
}
