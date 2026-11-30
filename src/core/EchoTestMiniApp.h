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



#ifndef MM_ECHOTESTMINIAPP_H
#define MM_ECHOTESTMINIAPP_H

#include <QString>

#include <memory>

class MiniAppPlugin;
class MiniAppServer;
class PluginBridgeServer;

/**
 * @class EchoTestMiniApp
 * @brief The echo test bundle (`sdk/bundles/echo/`) as a mini-app plugin, `net.beebeep.test.echo-web`, for `--test-plugin` in a Debug build.
 *
 * The scenario harness's page: it connects, shows the participants and
 * echoes every datum back. **Deliberately unsigned**: a test bundle read
 * from the source tree, never shipped, registered only by the flag the
 * in-process echo plugin already needs. Its `manifest.json` is a real
 * bundle manifest (MiniAppManifest, its file list written by
 * `sdk/bundle_manifest.py`), so the page a session serves is checked
 * the way any bundle's is.
 */
class EchoTestMiniApp
{
public:
  EchoTestMiniApp() = delete;

  static const QString c_pluginId;
  static const QString c_correspondenceMode;
  static const QString c_liveMode;

  /** @brief The plugin over folder's `manifest.json` and the files it lists; nullptr when the manifest is missing or not a bundle manifest of the echo plugin. */
  [[nodiscard]] static std::unique_ptr<MiniAppPlugin> create( const QString& folder, PluginBridgeServer& server, MiniAppServer& mini_app_server );
};

#endif // MM_ECHOTESTMINIAPP_H
