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

#ifndef MM_CHATARCHIVEIMAGEPROVIDER_H
#define MM_CHATARCHIVEIMAGEPROVIDER_H

#include <QQuickImageProvider>

class ChatArchiveImageCache;

/**
 * @class ChatArchiveImageProvider
 * @brief Serves `image://archive/<sha-256 hex>`: an archived thumbnail, from ChatArchiveImageCache, scaled to the height asked.
 *
 * **Never reads the database itself**: an image provider answers
 * synchronously, from whatever thread the engine picks, and `beecache.db`
 * lives on the database thread. The entry model loads an archive's
 * thumbnails with its content and puts them in the cache first.
 */
class ChatArchiveImageProvider : public QQuickImageProvider
{
public:
  explicit ChatArchiveImageProvider( const ChatArchiveImageCache& cache );

  QImage requestImage( const QString& id, QSize* size, const QSize& requested_size ) override;

private:
  const ChatArchiveImageCache& m_cache;
};

#endif // MM_CHATARCHIVEIMAGEPROVIDER_H
