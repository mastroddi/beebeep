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


#ifndef MM_MINIAPPSCREENSHOTPROVIDER_H
#define MM_MINIAPPSCREENSHOTPROVIDER_H

#include <QImage>
#include <QQuickImageProvider>
#include <QUrl>

class CoreClient;

/**
 * @class MiniAppScreenshotProvider
 * @brief A Mini App's screenshot for its info card, read from its bundle's folder when the card shows it: `image://miniappshot/<plugin id>/<version>`.
 *
 * **Read only when asked, and only once its hash matches**: the WebP the
 * signed manifest lists is read from the folder the Mini App was registered
 * from (CoreStatePlugins::pluginOrigin()), at most
 * MiniAppManifest::c_screenshotMaxBytes and one byte more, and its SHA-256
 * compared with the manifest's before anything decodes it; a file changed
 * since, missing or too big is no picture, and the card shows none. Never at
 * registration: the screenshot is for a person who opened the card, and a
 * list of Mini Apps never pays for it. The version is in the URL only to
 * change it, as MiniAppIconProvider's.
 *
 * **Deliberately synchronous and uncached**: one card shows one picture of
 * at most 24 KB; QML's own cache keeps it by its URL.
 */
class MiniAppScreenshotProvider : public QQuickImageProvider
{
public:
  /** @param client The door to Core, whose published state says where each bundle is; must outlive this provider. */
  explicit MiniAppScreenshotProvider( CoreClient& client );

  /** @brief The URL QML shows plugin_id's screenshot by, at version: the one place that writes it. */
  [[nodiscard]] static QUrl url( const QString& plugin_id, quint32 version );

  /**
   * @param id "<plugin id>" or "<plugin id>/<version>".
   * @param size Set to the image's size: empty when there is none.
   * @param requestedSize Ignored: the screenshot is small, and the card scales it.
   */
  QImage requestImage( const QString& id, QSize* size, const QSize& requestedSize ) override;

private:
  CoreClient& m_client;
};

#endif // MM_MINIAPPSCREENSHOTPROVIDER_H
