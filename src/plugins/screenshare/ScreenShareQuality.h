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


#ifndef MM_SCREENSHAREQUALITY_H
#define MM_SCREENSHAREQUALITY_H

#include <QtGlobal>

/**
 * @brief How faithful an Image operation's pixels are: what the sharer's classifier chose. Local, never on the wire.
 */
enum class ScreenShareQuality : quint8
{
  Lossless, /**< PNG, indexed, WebP lossless, a fill: the exact pixels. */
  Still,    /**< JPEG or WebP at its still quality: near lossless. */
  Moving    /**< JPEG or WebP at its moving quality or lower: to be refreshed once the area stops changing. */
};

#endif // MM_SCREENSHAREQUALITY_H
