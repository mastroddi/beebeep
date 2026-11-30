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

#ifndef MM_ATTACHMENTTHUMBNAILCACHE_H
#define MM_ATTACHMENTTHUMBNAILCACHE_H

#include <QByteArray>
#include <QHash>
#include <QMutex>
#include <QString>

/**
 * @class AttachmentThumbnailCache
 * @brief The picture attachments' thumbnails known this session, encoded, by the hex of the attachment's SHA-256: what AttachmentImageProvider serves.
 *
 * Filled by ChatMessageListModel, from `beecache.db` or from a thumbnail
 * it just made. **Encoded bytes, not images**: a thumbnail is a few
 * kilobytes as JPEG and a few hundred decoded, and the QML engine keeps
 * its own decoded copy of what is on screen. Never emptied during a
 * session: a thousand pictures seen are a few tens of megabytes at most.
 * **Guarded by a mutex**: the QML engine may ask an image provider from
 * its own loader thread.
 */
class AttachmentThumbnailCache
{
public:
  AttachmentThumbnailCache() = default;
  AttachmentThumbnailCache( const AttachmentThumbnailCache& ) = delete;
  AttachmentThumbnailCache& operator=( const AttachmentThumbnailCache& ) = delete;
  AttachmentThumbnailCache( AttachmentThumbnailCache&& ) = delete;
  AttachmentThumbnailCache& operator=( AttachmentThumbnailCache&& ) = delete;

  /** @brief Keeps bytes under hash_hex; the first bytes stay (the same hash is the same picture). */
  void insert( const QString& hash_hex, const QByteArray& bytes );

  [[nodiscard]] bool contains( const QString& hash_hex ) const;

  /** @return The bytes kept under hash_hex; a null QByteArray when none are. */
  [[nodiscard]] QByteArray bytes( const QString& hash_hex ) const;

  [[nodiscard]] int size() const;

private:
  mutable QMutex m_mutex;
  QHash<QString, QByteArray> m_bytes;
};

#endif // MM_ATTACHMENTTHUMBNAILCACHE_H
