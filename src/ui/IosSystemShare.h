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

#ifndef MM_IOSSYSTEMSHARE_H
#define MM_IOSSYSTEMSHARE_H

#include "SystemShareInterface.h"

/**
 * @class IosSystemShare
 * @brief SystemShareInterface on iOS's share sheet: a UIActivityViewController on the file, AirDrop and "Save to Files" among its ways.
 *
 * Presented from the top view controller of the window's own UIView, so a
 * sheet already shown by BeeBEEP (the photo picker) is never asked to
 * present. done() is called in the presentation's completion, on the main
 * thread (Qt's own on iOS); the person's choice, or a cancel, is the
 * system's and nothing of it comes back.
 *
 * **Always a popover source**: on the iPad the sheet is a popover and
 * UIKit raises an exception when it has none. It points at the message's
 * bubble (ShareSheetAnchor::inView(), the window's points being the view's
 * own), or at the view's centre with no arrow when the bubble is unknown or
 * out of sight. A phone ignores it, the sheet rising from the bottom.
 */
class IosSystemShare : public SystemShareInterface
{
public:
  [[nodiscard]] bool isAvailable() const override { return true; }
  void share( const QString& file_path, const QString& mime_type, QWindow* window, const QRectF& anchor_rect,
              std::function<void( const QString& error )> done ) override;
};

#endif // MM_IOSSYSTEMSHARE_H
