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


#ifndef MM_SCREENSHAREENCODEDFRAME_H
#define MM_SCREENSHAREENCODEDFRAME_H

#include "ScreenShareOperation.h"

#include <QList>
#include <QPoint>
#include <QSize>
#include <QUuid>

/**
 * @struct ScreenShareEncodedFrame
 * @brief One frame the encoder made for one viewer: its operations, whether it is a keyframe, the stream's size and the pointer.
 *
 * Empty (no operation, not a keyframe) when nothing changed for that
 * viewer: the session sends nothing, its keep-alive covers the silence.
 */
struct ScreenShareEncodedFrame
{
  QUuid viewer;
  QList<ScreenShareOperation> operations;
  bool keyframe{ false };
  QSize size;
  QPoint cursor{ -1, -1 };
  int tilesRefreshed{ 0 };

  [[nodiscard]] bool isEmpty() const noexcept { return operations.isEmpty() && !keyframe; }
};

#endif // MM_SCREENSHAREENCODEDFRAME_H
