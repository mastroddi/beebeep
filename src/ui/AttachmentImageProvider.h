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

#ifndef MM_ATTACHMENTIMAGEPROVIDER_H
#define MM_ATTACHMENTIMAGEPROVIDER_H

#include <QQuickImageProvider>

class AttachmentThumbnailCache;

/**
 * @class AttachmentImageProvider
 * @brief Serves `image://attachment/<sha-256 hex>`: a picture attachment's thumbnail, from AttachmentThumbnailCache, decoded and scaled down to the size asked.
 *
 * **Never reads the database itself**, as ChatArchiveImageProvider: an
 * image provider answers synchronously from whatever thread the engine
 * picks, and `beecache.db` lives on the database thread. The chat's model
 * puts a thumbnail in the cache before it gives its row the URL.
 */
class AttachmentImageProvider : public QQuickImageProvider
{
public:
  explicit AttachmentImageProvider( const AttachmentThumbnailCache& cache );

  QImage requestImage( const QString& id, QSize* size, const QSize& requested_size ) override;

private:
  const AttachmentThumbnailCache& m_cache;
};

#endif // MM_ATTACHMENTIMAGEPROVIDER_H
