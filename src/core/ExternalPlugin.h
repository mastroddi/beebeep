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


#ifndef MM_EXTERNALPLUGIN_H
#define MM_EXTERNALPLUGIN_H

#include "PluginInterface.h"
#include "PluginManifestFile.h"

class ExternalAppLauncherInterface;
class PluginBridgeServer;

/**
 * @class ExternalPlugin
 * @brief A plugin that is an app of its own, from an external manifest: its sessions are ExternalPluginEndpoints on the plugin bridge.
 *
 * The external bridge is one more implementation of the same interface:
 * the host registers it, invites to it and runs its sessions exactly as
 * a library's; nothing of it is loaded into BeeBEEP's process. Built
 * and owned by PluginLoader, which unregisters it before the bridge and
 * Core go.
 */
class ExternalPlugin : public PluginInterface
{
public:
  ExternalPlugin( const PluginManifestFile& manifest, const QString& folder_path, PluginBridgeServer& server, ExternalAppLauncherInterface& launcher );

  [[nodiscard]] PluginManifest manifest() const override;
  [[nodiscard]] PluginSessionInterface* createSession( const QUuid& session_id, const QString& mode_id, PluginHostInterface* host ) override;

  /** @brief The folder the manifest was read from: the app's working directory and %PLUGIN_DIR%. */
  [[nodiscard]] const QString& folderPath() const noexcept { return m_folderPath; }

private:
  const PluginManifestFile m_manifestFile;
  const QString m_folderPath;
  const PluginManifest m_manifest; /**< Built once: stable for the plugin's life, and the host asks for it in its lookups. */
  PluginBridgeServer& m_server;
  ExternalAppLauncherInterface& m_launcher;
};

#endif // MM_EXTERNALPLUGIN_H
