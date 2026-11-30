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

#ifndef MM_CHATARCHIVEMEDIA_H
#define MM_CHATARCHIVEMEDIA_H

#include <QByteArray>

/**
 * @struct ChatArchiveMedia
 * @brief A file an archive shows that existed nowhere else once its installation is gone: a thumbnail or a voice message.
 *
 * Stored in `beecache.db` once per content, whatever number of archives
 * show it. **Never the person's own files** (a document, a photo in
 * Downloads): an archive reaches those by their links only.
 */
struct ChatArchiveMedia
{
  /** @brief Persisted: explicit values, append-only. */
  enum class Kind : int
  {
    Thumbnail = 0, ///< The small picture shown under an image sent or received.
    Voice = 1,     ///< A recorded voice message, played in our own player.
    NumKinds
  };

  QByteArray contentHash; ///< SHA-256 of bytes.
  Kind kind = Kind::Thumbnail;
  QByteArray bytes;
};

#endif // MM_CHATARCHIVEMEDIA_H
