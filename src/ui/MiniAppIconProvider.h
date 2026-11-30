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


#ifndef MM_MINIAPPICONPROVIDER_H
#define MM_MINIAPPICONPROVIDER_H

#include <QImage>
#include <QQuickImageProvider>
#include <QUrl>

class CoreClient;

/**
 * @class MiniAppIconProvider
 * @brief A Mini App's own icon for QML's Image, masked as MiniAppIcon draws it everywhere: `image://miniapp/<plugin id>/<version>`.
 *
 * The bundle's PNG comes from the state Core published last
 * (CoreStatePlugins::miniAppInfo(), checked against the signed manifest
 * there); it is decoded and clipped here, at the size asked, or the
 * bundle's own side when none is. **The version is in the URL only to
 * change it**: QML caches a picture by its URL, so a newer copy of the Mini
 * App, which may bring a new icon, must be a new URL; it is never read.
 * PluginController's plugin map gives the URL (`iconUrl`), empty for a
 * plugin with no icon of its own, whose caller keeps its category's icon --
 * asked anyway, the answer is an empty image.
 *
 * **Deliberately synchronous and uncached**: an icon is at most 24 KB and
 * a screen shows a handful, each once per URL thanks to QML's own cache;
 * an asynchronous request would read the shared state off the GUI thread.
 */
class MiniAppIconProvider : public QQuickImageProvider
{
public:
  /** @param client The door to Core, whose published state holds the icons; must outlive this provider. */
  explicit MiniAppIconProvider( CoreClient& client );

  /** @brief The URL QML shows plugin_id's icon by, at version: the one place that writes it. */
  [[nodiscard]] static QUrl url( const QString& plugin_id, quint32 version );

  /**
   * @param id "<plugin id>" or "<plugin id>/<version>".
   * @param size Set to the image's size: empty when there is no icon.
   * @param requestedSize The side asked (the larger of the two when they differ); none: the bundle's own.
   */
  QImage requestImage( const QString& id, QSize* size, const QSize& requestedSize ) override;

private:
  CoreClient& m_client;
};

#endif // MM_MINIAPPICONPROVIDER_H
