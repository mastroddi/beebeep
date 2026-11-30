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

#ifndef MM_SHARESHEETANCHOR_H
#define MM_SHARESHEETANCHOR_H

#include <QRectF>
#include <QSizeF>

/**
 * @namespace ShareSheetAnchor
 * @brief Where the system's share sheet points inside the view it is shown from: the iPad's popover, the Mac's picker.
 *
 * SystemShare hands the adapters the message's bubble in the window's
 * coordinates, origin top-left as Qt has it. The adapter's view may have
 * its origin bottom-left (an unflipped NSView), the bubble may be partly
 * scrolled out of sight, or there may be no bubble at all; this is the one
 * rule for all three, kept out of the Objective-C so a test proves it on
 * every system.
 */
namespace ShareSheetAnchor
{

/**
 * @brief anchor_rect in the view's own coordinates, clipped to the view.
 * @param anchor_rect What the sheet points at, in the window's coordinates (origin top-left); empty when none is known.
 * @param view_size The view's size, in the same units (logical points).
 * @param origin_at_bottom True for a view whose Y grows upwards (an NSView whose isFlipped is NO).
 * @return The visible part of the anchor; when nothing of it is visible, an empty rect at the view's centre, where a sheet with no arrow is shown.
 */
[[nodiscard]] QRectF inView( const QRectF& anchor_rect, const QSizeF& view_size, bool origin_at_bottom ) noexcept;

} // namespace ShareSheetAnchor

#endif // MM_SHARESHEETANCHOR_H
