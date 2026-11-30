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


#ifndef MM_SCREENSHAREVIDEODETECTOR_H
#define MM_SCREENSHAREVIDEODETECTOR_H

#include <QtGlobal>

/**
 * @class ScreenShareVideoDetector
 * @brief Says when a share shows a film: many tiles moving at every capture, for long enough -- and when it stops.
 *
 * Plain, on the encoder's clock. Fed once per capture with how many tiles
 * move (the encoder leaves out those a scroll brings: a page scrolled is
 * not a film), it turns on once the count has stayed at tiles_min or more
 * for detect_msecs, and off once it has stayed under it as long: a window
 * switched or a page jumped changes many tiles once, never for seconds.
 */
class ScreenShareVideoDetector
{
public:
  ScreenShareVideoDetector( int tiles_min, qint64 detect_msecs ) noexcept;

  /** @brief One capture's count of moving tiles at now_msecs. */
  void update( int moving_tiles, qint64 now_msecs ) noexcept;
  [[nodiscard]] bool isVideo() const noexcept { return m_video; }
  /** @brief Starts again from "no film", as at the start: a share paused and resumed is no film until one is found anew. switchesOn() is kept. */
  void reset() noexcept;
  /** @brief How many times it turned on: what a replay counts. */
  [[nodiscard]] int switchesOn() const noexcept { return m_switchesOn; }

private:
  int m_tilesMin;
  qint64 m_detectMsecs;
  bool m_video = false;
  qint64 m_otherSideSinceMsecs = -1; ///< since when the count says the opposite of m_video; -1 while it agrees
  int m_switchesOn = 0;
};

#endif // MM_SCREENSHAREVIDEODETECTOR_H
