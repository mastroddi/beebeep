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

#ifndef MM_VAULTIMAGEPROVIDER_H
#define MM_VAULTIMAGEPROVIDER_H

#include <QQuickAsyncImageProvider>
#include <QUrl>
#include <QUuid>

class CoreClient;

/**
 * @class VaultImageProvider
 * @brief A screenshot BeeBEEP made and sent, shown from the vault: `image://vault/<message uuid>`.
 *
 * Each request is a VaultImageResponse: Core finds the message's Send row
 * and reads the vault on the database thread, the picture is decoded on
 * the thread pool. Only a row of kind VaultKind::Screenshot is shown; any
 * other message, a person's own file or a content hash is an error.
 * `image://attachment` keeps serving the thumbnails.
 *
 * **Deliberately no grants or tokens, the URL naming the message**: the
 * only code that can name this provider runs in the application's own
 * QML engine -- its screens, and a plugin's session screen loaded into
 * that engine. A plugin is a signed native library loaded into this
 * process and runs with the process's rights: it could read the vault
 * through Core as easily as through a URL, so a token would guard
 * nothing from it. A Mini App runs in a WebView with no image:// access.
 * What the URL never carries is the content hash: a message uuid shows
 * one message, and only what that message sent.
 */
class VaultImageProvider : public QQuickAsyncImageProvider
{
public:
  /** @param client The door to Core; must outlive this provider and every response it made. */
  explicit VaultImageProvider( CoreClient& client );

  /** @brief The URL QML shows message_uuid's screenshot by: the one place that writes it. */
  [[nodiscard]] static QUrl url( const QUuid& message_uuid );

  /**
   * @param id The message uuid, with or without braces.
   * @param requestedSize The Image's sourceSize; invalid for the picture's own size.
   * @return A response the engine owns.
   */
  [[nodiscard]] QQuickImageResponse* requestImageResponse( const QString& id, const QSize& requestedSize ) override;

private:
  CoreClient& m_client;
};

#endif // MM_VAULTIMAGEPROVIDER_H
