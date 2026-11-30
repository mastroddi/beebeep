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


#include "ExternalPlugin.h"
#include "ExternalPluginEndpoint.h"

ExternalPlugin::ExternalPlugin( const PluginManifestFile& manifest, const QString& folder_path, PluginBridgeServer& server, ExternalAppLauncherInterface& launcher )
 : m_manifestFile( manifest ),
   m_folderPath( folder_path ),
   m_manifest( manifest.toPluginManifest( folder_path ) ),
   m_server( server ),
   m_launcher( launcher )
{
}

PluginManifest ExternalPlugin::manifest() const
{
  return m_manifest;
}

PluginSessionInterface* ExternalPlugin::createSession( const QUuid& session_id, const QString& mode_id, PluginHostInterface* host )
{
  const PluginMode mode = m_manifest.mode( mode_id );
  if( mode.id.isEmpty() )
    return nullptr;
  return new ExternalPluginEndpoint( session_id, m_manifestFile, m_folderPath, mode, host, m_server, m_launcher );
}
