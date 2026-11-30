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


#ifndef MM_ECHOTESTPLUGIN_H
#define MM_ECHOTESTPLUGIN_H

#include "PluginInterface.h"

/**
 * @class EchoTestPlugin
 * @brief The in-process plugin `--test-plugin` registers so that the scenario harness can drive a session before any real plugin exists.
 *
 * Id `net.beebeep.test.echo`, three modes: `correspondence` (persistent, any path),
 * `live` (LiveTurnBased, two to four players, a relay hop fine, the live
 * channel -- its sessions carry EchoTestLiveProbe) and `ring` (a call's
 * shape with no audio: RealTime, two players, direct, the live channel, it
 * rings, a header button, the microphone asked). Every
 * session answers the data it receives with "echo:" + the bytes, Fresh,
 * to its sender -- unless the bytes already start with "echo:", so two
 * echo plugins never ping-pong. Registered by CoreBootstrap in a Debug
 * build of the GUI executable only (`--no-gui` included), never by
 * beebeep-relay: a test aid, not a feature.
 */
class EchoTestPlugin : public PluginInterface
{
public:
  EchoTestPlugin();
  ~EchoTestPlugin() override = default;

  [[nodiscard]] PluginManifest manifest() const override;
  [[nodiscard]] PluginSessionInterface* createSession( const QUuid& session_id, const QString& mode_id, PluginHostInterface* host ) override;

  static const QString c_pluginId;
  static const QString c_correspondenceMode;
  static const QString c_liveMode;
  static const QString c_ringingMode;
  static const QString c_screenMode;
  /** @brief The screen mode's first session option: a switch the sharing bar shows, which the session only remembers. */
  static const QString c_screenOption;
  /** @brief Its second, with a state word ("held"): the bar's sentence ends with it while the switch is on. */
  static const QString c_screenHoldOption;
  static const QString c_soloMode;

private:
  PluginManifest m_manifest;
};

#endif // MM_ECHOTESTPLUGIN_H
