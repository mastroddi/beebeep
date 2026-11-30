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

#ifndef MM_CHATARCHIVEIMAGECACHE_H
#define MM_CHATARCHIVEIMAGECACHE_H

#include <QHash>
#include <QImage>
#include <QMutex>
#include <QString>

/**
 * @class ChatArchiveImageCache
 * @brief The thumbnails of the archives open on screen, decoded, by the hex of their SHA-256: what ChatArchiveImageProvider serves.
 *
 * Filled by ChatArchiveEntryModel when it loads an archive (the thumbnails
 * come with its content, in one round trip to `beecache.db`) and emptied
 * when it lets the archive go; counted per hash, so two open views of the
 * same picture never take it from each other. **Guarded by a mutex**: the
 * QML engine may ask an image provider from its own loader thread.
 */
class ChatArchiveImageCache
{
public:
  ChatArchiveImageCache() = default;
  ChatArchiveImageCache( const ChatArchiveImageCache& ) = delete;
  ChatArchiveImageCache& operator=( const ChatArchiveImageCache& ) = delete;
  ChatArchiveImageCache( ChatArchiveImageCache&& ) = delete;
  ChatArchiveImageCache& operator=( ChatArchiveImageCache&& ) = delete;

  /** @brief Holds image under hash_hex once more. */
  void retain( const QString& hash_hex, const QImage& image );

  /** @brief Lets go of hash_hex once; the image goes with the last holder. */
  void release( const QString& hash_hex );

  /** @return The image held under hash_hex; a null image when none is. */
  [[nodiscard]] QImage image( const QString& hash_hex ) const;

  [[nodiscard]] int size() const;

private:
  mutable QMutex m_mutex;
  QHash<QString, QImage> m_images;
  QHash<QString, int> m_holders;
};

#endif // MM_CHATARCHIVEIMAGECACHE_H
