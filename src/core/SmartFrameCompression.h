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

#ifndef MM_SMARTFRAMECOMPRESSION_H
#define MM_SMARTFRAMECOMPRESSION_H

#include "Message.h"

/**
 * @brief Decides, per link, whether a frame is worth a deflate trial: always, but for a file chunk after one that did not shrink.
 *
 * **Deliberately only FileChunk**: it is the one frame that is both large
 * and often already compressed -- a photo, a video, an archive -- where a
 * trial costs a full deflate of a megabyte to learn nothing. Every other
 * frame is small or text and is always tried; FrameCompression keeps a
 * result only when it is smaller in any case.
 */
class SmartFrameCompression
{
public:
  /** File chunks sent raw without a trial after one that did not shrink: a transfer that does not compress stops paying for it, and is tried again now and then in case the next file does. */
  static constexpr int c_skipAfterIncompressible = 15;

  /**
   * @brief Whether a frame of type should be tried, counting a skipped file chunk.
   * @param type The frame's Message type.
   * @return False for a file chunk while the skip lasts; true otherwise.
   */
  [[nodiscard]] bool takeTrial( Message::Type type ) noexcept;

  /**
   * @brief What a trial of a frame of type gave: a file chunk that did not shrink starts the skip, one that did ends it.
   * @param type The frame's Message type.
   * @param shrank True when the frame went deflated.
   */
  void noteTrial( Message::Type type, bool shrank ) noexcept;

private:
  int m_fileChunksToSkip = 0;
};

#endif // MM_SMARTFRAMECOMPRESSION_H
