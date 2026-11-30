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



#include "EchoTestMiniApp.h"
#include "Log.h"
#include "MiniAppManifest.h"
#include "MiniAppPlugin.h"

#include <QDir>
#include <QFile>

const QString EchoTestMiniApp::c_pluginId = QStringLiteral( "net.beebeep.test.echo-web" );
const QString EchoTestMiniApp::c_correspondenceMode = QStringLiteral( "correspondence" );
const QString EchoTestMiniApp::c_liveMode = QStringLiteral( "live" );

std::unique_ptr<MiniAppPlugin> EchoTestMiniApp::create( const QString& folder, PluginBridgeServer& server, MiniAppServer& mini_app_server )
{
  QFile file( QDir( folder ).filePath( QStringLiteral( "manifest.json" ) ) );
  if( !file.open( QIODevice::ReadOnly ) )
    return nullptr;
  QString error;
  const MiniAppManifest manifest = MiniAppManifest::fromJson( file.readAll(), &error );
  if( !manifest.isValid() || manifest.id() != c_pluginId )
  {
    qCWarning( lcPlugins ) << "EchoTestMiniApp: the echo bundle's manifest is not usable:" << qPrintable( error );
    return nullptr;
  }
  return std::make_unique<MiniAppPlugin>( manifest.toPluginManifest( QString() ), manifest.info( QString() ), folder, manifest.entry(), manifest.files(), server, mini_app_server );
}
