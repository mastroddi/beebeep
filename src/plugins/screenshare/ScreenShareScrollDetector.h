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


#ifndef MM_SCREENSHARESCROLLDETECTOR_H
#define MM_SCREENSHARESCROLLDETECTOR_H

#include <QImage>
#include <QRect>

/**
 * @class ScreenShareScrollDetector
 * @brief Finds a vertical scroll between two captures: the band of the newest that is the previous one moved up or down.
 *
 * Plain and stateless. The method of the remote-desktop products, made
 * robust to what moves differently beside a scrolled page -- its scroll
 * bar, a fixed side panel: the changed area is cut into **strips** one
 * tile wide, and within each strip every window of 16 rows of the previous
 * capture whose hash is unique there votes for the displacement that
 * brings it to an equal window of the newest one -- a window, because the
 * rows of a bar or of big letters repeat and only their edges place them. The displacement with the most votes is
 * then **verified with memcmp**, row by row and strip by strip, and the
 * largest rectangle of adjacent strips and rows that all match, at least
 * min_rows high, is the scroll: newest( x, y ) == previous( x, y + dy )
 * over it. Exact by construction -- a hash only proposes, the bytes decide.
 */
class ScreenShareScrollDetector
{
public:
  /**
   * @brief Looks for a vertical scroll inside area (both captures Format_RGB32, one size).
   * @param previous The capture before.
   * @param current The newest capture.
   * @param area The changed region of current, in pixels; only it is searched.
   * @param strip_width The strips' width: the tile size, so a band ends where the grid does.
   * @param min_rows The fewest rows a band may have.
   * @param destination Where the band is in the newest capture.
   * @param dy The band came from destination moved by dy rows in the previous capture (positive: the page went up).
   * @return False when there is no such band.
   */
  [[nodiscard]] static bool detect( const QImage& previous, const QImage& current, const QRect& area, int strip_width, int min_rows,
                                    QRect* destination, int* dy );
};

#endif // MM_SCREENSHARESCROLLDETECTOR_H
