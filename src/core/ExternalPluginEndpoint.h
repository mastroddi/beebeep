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


#ifndef MM_EXTERNALPLUGINENDPOINT_H
#define MM_EXTERNALPLUGINENDPOINT_H

#include "BridgeSessionEndpoint.h"
#include "PluginManifestFile.h"

class ExternalAppLauncherInterface;

/**
 * @class ExternalPluginEndpoint
 * @brief One session of an external plugin: launches its app, which then speaks the plugin bridge.
 *
 * The bridge side -- events, commands, the hold, the app gone -- is
 * BridgeSessionEndpoint's. This class adds the process: at the first
 * onStarted() (a start or a resume) it mints a one-time token, hands it
 * to the bridge as a digest and to the app in its environment, and
 * launches the app. The token dies in `[Plugins] bridgeTokenSecs` if
 * nobody used it. **An app cannot be brought back into a running
 * session**: the app gone suspends a persistent session and ends a live
 * one (BridgeSessionEndpoint).
 */
class ExternalPluginEndpoint : public BridgeSessionEndpoint
{
  Q_OBJECT
public:
  ExternalPluginEndpoint( const QUuid& session_id, const PluginManifestFile& manifest, const QString& folder_path, const PluginMode& mode,
                          PluginHostInterface* host, PluginBridgeServer& server, ExternalAppLauncherInterface& launcher, QObject* parent = nullptr );

  /** @brief The environment variable that carries the token (never an argument). */
  static const char* const c_tokenVariable;
  /** @brief The environment variable that carries %ENDPOINT%. */
  static const char* const c_endpointVariable;
  /** @brief The environment variable that carries %SESSION%. */
  static const char* const c_sessionVariable;
  /** @brief The environment variable that carries %MODE%. */
  static const char* const c_modeVariable;

protected:
  void open() override;
  [[nodiscard]] QString unavailableText( bool never_came ) const override;

private:
  [[nodiscard]] QString substitute( QString argument ) const;
  [[nodiscard]] QString resolveProgram() const;

  const PluginManifestFile m_manifest;
  const QString m_folderPath;
  ExternalAppLauncherInterface& m_launcher;
};

#endif // MM_EXTERNALPLUGINENDPOINT_H
