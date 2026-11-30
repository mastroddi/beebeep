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


#ifndef MM_SCREENSHAREPLUGIN_H
#define MM_SCREENSHAREPLUGIN_H

#include "PluginInterface.h"

#include <QObject>

/**
 * @class ScreenSharePlugin
 * @brief Screen sharing: one mode, "screen", the inviter's screen shown to the other participant on a direct link.
 *
 * Category Communication; the mode is RealTime, two participants in P1,
 * needs a direct link, is never persisted, has the conversation header's
 * button with the theme's monitor, and **captures the screen**
 * (PluginMode::capturesScreen): BeeBEEP confirms before the invitation
 * and keeps "You are sharing your screen" with its Stop in view, and the
 * rc's AllowScreenCapture removes the mode. No live channel in v1: the
 * frames ride the session's send() on TCP, paced by their acks.
 *
 * **Built for every platform, shares only on a desktop**: on Android and
 * iOS it is linked into the app and joins a share when invited, never
 * offers one (PluginMode::offeredHere false, BEEBEEP_SCREENSHARE_VIEWER_ONLY)
 * -- a phone watches a screen, it has none to share.
 *
 * **Links Qt, never `core`**: the headers it includes from `core` are the
 * plugin SDK's.
 */
class ScreenSharePlugin : public QObject, public PluginInterface
{
  Q_OBJECT
  Q_PLUGIN_METADATA( IID BEEBEEP_PLUGIN_IID FILE "manifest.json" )
  Q_INTERFACES( PluginInterface )
public:
  static const QString c_pluginId;
  static const QString c_screenMode;

  ScreenSharePlugin();
  ~ScreenSharePlugin() override = default;

  [[nodiscard]] PluginManifest manifest() const override;
  [[nodiscard]] PluginSessionInterface* createSession( const QUuid& session_id, const QString& mode_id, PluginHostInterface* host ) override;
  /** @brief The share's GUI side (ScreenShareGuiPart), on the GUI thread: the sharer's capture, the viewer's picture. */
  [[nodiscard]] QObject* createGuiPart( const QUuid& session_id, const QString& mode_id, PluginGuiLink* link ) override;

private:
  PluginManifest m_manifest;
};

#endif // MM_SCREENSHAREPLUGIN_H
