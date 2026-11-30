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


#ifndef MM_SCREENSHARETILECHOICE_H
#define MM_SCREENSHARETILECHOICE_H

#include "ScreenShareOperation.h"

#include <QByteArray>
#include <QList>
#include <QPair>

/**
 * @struct ScreenShareTileChoice
 * @brief What ScreenShareTileClassifier chose for one image tile: the operation, whether it is lossy, and what it encoded on the way.
 *
 * Made on any thread, read back on the encoder's: the encoder then gives
 * the operation its cache slot, counts it, and keeps what was encoded in
 * its memo. A plain data holder.
 */
struct ScreenShareTileChoice
{
  /** @brief Which counter the tile goes to. */
  enum class Kind
  {
    Indexed,
    Png,
    JpegMoving,
    JpegStill,
    Webp,      ///< WebP lossless
    WebpLossy, ///< WebP lossy, moving or still
  };

  ScreenShareOperation operation; ///< an Image, its slot left at -1
  bool lossy{ false };            ///< the refresh is to send it again once it stays
  Kind kind{ Kind::Indexed };
  QList<QPair<QPair<quint64, quint16>, QByteArray>> encoded; ///< (memo key, bytes) encoded for this choice, empty bytes for a refusal: for the memo
  int memoHits{ 0 };
};

#endif // MM_SCREENSHARETILECHOICE_H
