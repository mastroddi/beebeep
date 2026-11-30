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

#ifndef MM_MACSYSTEMSHARE_H
#define MM_MACSYSTEMSHARE_H

#include "SystemShareInterface.h"

/**
 * @class MacSystemShare
 * @brief SystemShareInterface on macOS's sharing picker: an NSSharingServicePicker on the file, AirDrop, Mail and Messages among its ways.
 *
 * Shown beside the message's bubble, in the window's own NSView.
 * done() is called once the picker is shown; what the person picks, or a
 * dismissal, is the system's and nothing of it comes back.
 *
 * **The view's Y is read, never assumed**: Qt's coordinates have their
 * origin top-left, an NSView's bottom-left unless it says isFlipped.
 * ShareSheetAnchor::inView() turns the bubble round when the view is not
 * flipped, or the picker would point at its mirrored place.
 */
class MacSystemShare : public SystemShareInterface
{
public:
  [[nodiscard]] bool isAvailable() const override { return true; }
  void share( const QString& file_path, const QString& mime_type, QWindow* window, const QRectF& anchor_rect,
              std::function<void( const QString& error )> done ) override;
};

#endif // MM_MACSYSTEMSHARE_H
