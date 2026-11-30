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



#include "MiniAppPlugin.h"
#include "MiniAppSession.h"
#include "PluginBridgeServer.h"

namespace
{
/** Every bundle is shown by BeeBEEP's own screen, which holds the page in a web view or hands it to the browser. */
PluginManifest withSessionScreen( PluginManifest manifest )
{
  manifest.sessionScreenUrl = QStringLiteral( "qrc:/qt/qml/BeeBEEP/src/qml/screens/MiniAppSessionScreen.qml" );
  return manifest;
}
} // anonymous namespace

MiniAppPlugin::MiniAppPlugin( const PluginManifest& manifest, const MiniAppInfo& info, const QString& folder_path, const QString& entry, const QHash<QString, QByteArray>& files,
                              PluginBridgeServer& server, MiniAppServer& mini_app_server )
 : m_manifest( withSessionScreen( manifest ) ),
   m_info( info ),
   m_folderPath( folder_path ),
   m_entry( entry ),
   m_files( files ),
   m_server( server ),
   m_miniAppServer( mini_app_server )
{
}

PluginManifest MiniAppPlugin::manifest() const
{
  return m_manifest;
}

bool MiniAppPlugin::replaceBundle( const PluginManifest& manifest, const MiniAppInfo& info, const QString& folder_path, const QString& entry, const QHash<QString, QByteArray>& files )
{
  if( manifest.id != m_manifest.id )
    return false;
  m_manifest = withSessionScreen( manifest );
  m_info = info;
  m_folderPath = folder_path;
  m_entry = entry;
  m_files = files;
  return true;
}

PluginSessionInterface* MiniAppPlugin::createSession( const QUuid& session_id, const QString& mode_id, PluginHostInterface* host )
{
  const PluginMode mode = m_manifest.mode( mode_id );
  if( mode.id.isEmpty() )
    return nullptr;
  // The bundle is read, and checked, when the session opens -- never earlier, so what is served is what was checked then. **By value**:
  // a newer copy replacing this one in place (replaceBundle()) never changes what a session created before it was given.
  auto bundle_source = [ folder = m_folderPath, entry = m_entry, files = m_files, icon = m_info.iconPng, &server = m_server ]( QString* error )
  {
    MiniAppBundle bundle = MiniAppBundle::load( folder, entry, files, server.config().bundleMaxBytes, error );
    bundle.setIconPng( icon ); // the one checked at registration, the browser tab's
    return bundle;
  };
  return new MiniAppSession( session_id, m_manifest.id, m_manifest.name, mode, host, m_server, m_miniAppServer, bundle_source );
}
