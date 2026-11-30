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



#ifndef MM_MINIAPPPLUGIN_H
#define MM_MINIAPPPLUGIN_H

#include "MiniAppInfo.h"
#include "PluginInterface.h"
#include "PluginManifest.h"

#include <QByteArray>
#include <QHash>
#include <QString>

class MiniAppServer;
class PluginBridgeServer;

/**
 * @class MiniAppPlugin
 * @brief A plugin that is a mini-app bundle: its sessions are MiniAppSessions, its page served by MiniAppServer.
 *
 * **One plugin per bundle, never one "runtime" plugin for them all**: the
 * registry, the capability a peer announces, an invitation's `pluginId` and
 * the rc file's category switch are all per plugin id -- a single plugin
 * hosting N bundles would announce itself, not each game, and could not
 * be a game and a utility at once. What the runtime shares between bundles
 * (the web server, the bridge) is passed in, as ExternalPlugin's bridge is.
 *
 * **A newer copy replaces the bundle in place** (replaceBundle()): the same object stays registered, so no session of it ends --
 * a session reads its files into memory when it opens (MiniAppSession::open()) and keeps them; the next session opens on the new ones.
 */
class MiniAppPlugin : public PluginInterface
{
public:
  /**
   * @param manifest The plugin manifest the bundle's own manifest was turned into.
   * @param info What the manifest says of the bundle for a person, in BeeBEEP's language, its icon checked (PluginLoader).
   * @param folder_path The bundle's folder: its files, read when a session opens.
   * @param entry The page a session opens, one of files.
   * @param files Every file the bundle serves, bundle-relative path -> SHA-256 (32 bytes): the manifest's signed list.
   * @param server Where a session's page upgrades its WebSocket; borrowed, must outlive this plugin.
   * @param mini_app_server Serves a session's page over HTTP; borrowed, must outlive this plugin.
   */
  MiniAppPlugin( const PluginManifest& manifest, const MiniAppInfo& info, const QString& folder_path, const QString& entry, const QHash<QString, QByteArray>& files,
                 PluginBridgeServer& server, MiniAppServer& mini_app_server );

  [[nodiscard]] PluginManifest manifest() const override;
  [[nodiscard]] PluginSessionInterface* createSession( const QUuid& session_id, const QString& mode_id, PluginHostInterface* host ) override;

  /** @brief The bundle's author, description, licence, release date, screenshot and icon: what the info card and the site show. */
  [[nodiscard]] const MiniAppInfo& info() const noexcept { return m_info; }

  /** @brief The bundle's folder. */
  [[nodiscard]] const QString& folderPath() const noexcept { return m_folderPath; }

  /**
   * @brief Becomes the newer copy of the same bundle: its manifest, info (its icon too), folder, entry and files. The caller (PluginLoader) has checked it
   * as it checks any bundle, and tells the host (PluginHost::pluginChanged()). False, and nothing changed, when manifest's id is another.
   */
  bool replaceBundle( const PluginManifest& manifest, const MiniAppInfo& info, const QString& folder_path, const QString& entry, const QHash<QString, QByteArray>& files );

private:
  PluginManifest m_manifest;
  MiniAppInfo m_info;
  QString m_folderPath;
  QString m_entry;
  QHash<QString, QByteArray> m_files;
  PluginBridgeServer& m_server;
  MiniAppServer& m_miniAppServer;
};

#endif // MM_MINIAPPPLUGIN_H
