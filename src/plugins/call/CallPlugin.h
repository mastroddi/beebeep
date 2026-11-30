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

#ifndef MM_CALLPLUGIN_H
#define MM_CALLPLUGIN_H

#include "PluginInterface.h"

#include <QObject>

/**
 * @class CallPlugin
 * @brief The voice call: one mode, "voice", a 1:1 call between two BeeBEEP on a direct link, the audio on the live channel.
 *
 * Category Communication; the mode rings (an incoming call), has the
 * conversation header's button with the theme's phone, asks the microphone
 * before the invitation and the answer, needs the live channel and a
 * direct link, and is never persisted. Every session is a CallSession,
 * its numbers read from the plugin's own settings group at its start.
 *
 * **Links Qt and BeeBEEP's audio library, never `core`**: the headers it
 * includes from `core` are the plugin SDK's.
 */
class CallPlugin : public QObject, public PluginInterface
{
  Q_OBJECT
  Q_PLUGIN_METADATA( IID BEEBEEP_PLUGIN_IID FILE "manifest.json" )
  Q_INTERFACES( PluginInterface )
public:
  static const QString c_pluginId;
  static const QString c_voiceMode;

  CallPlugin();
  ~CallPlugin() override = default;

  [[nodiscard]] PluginManifest manifest() const override;
  [[nodiscard]] PluginSessionInterface* createSession( const QUuid& session_id, const QString& mode_id, PluginHostInterface* host ) override;

private:
  PluginManifest m_manifest;
};

#endif // MM_CALLPLUGIN_H
