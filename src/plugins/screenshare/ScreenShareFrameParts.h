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


#ifndef MM_SCREENSHAREFRAMEPARTS_H
#define MM_SCREENSHAREFRAMEPARTS_H

#include "ScreenShareFramePayload.h"

#include <QList>
#include <QPoint>
#include <QSize>

/**
 * @class ScreenShareFrameParts
 * @brief Cuts one frame's operations into parts of at most a given size, in order, the last flagged LastPart.
 *
 * An operation never spans two parts: one larger than the size goes alone
 * in a part of its own (the encoder keeps its rectangles small enough that
 * it does not happen; the frame ceiling is 8 MiB). A frame with no
 * operation -- a keep-alive -- is one part.
 */
class ScreenShareFrameParts
{
public:
  /**
   * @param frame_seq The frame's sequence, the same in every part.
   * @param flags Keyframe, KeepAlive: copied to every part; LastPart is set here on the last.
   * @param size The stream's size.
   * @param cursor The pointer's position, (-1, -1) when it is not on the shared screen.
   * @param operations The frame's steps, in order.
   * @param max_part_bytes The most one part's bytes may be, header included.
   */
  [[nodiscard]] static QList<ScreenShareFramePayload> split( quint32 frame_seq, quint8 flags, const QSize& size, const QPoint& cursor,
                                                            const QList<ScreenShareOperation>& operations, int max_part_bytes );
};

#endif // MM_SCREENSHAREFRAMEPARTS_H
