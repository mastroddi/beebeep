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
#ifndef MM_MACWINDOWORDER_H
#define MM_MACWINDOWORDER_H

class QWindow;

/**
 * @class MacWindowOrder
 * @brief macOS only. A window put above the other programs' windows, BeeBEEP not activated.
 *
 * **Deliberately not QWindow::raise()**: on a window already in sight Qt's
 * also activates the program, whatever _q_showWithoutActivating says, and
 * what the person was typing elsewhere went into an open chat.
 */
class MacWindowOrder
{
public:
  /** @brief Orders window in front of every program's; nothing for a null or hidden one. Off the cocoa platform it is raise(). */
  static void orderInFront( QWindow* window );
};

#endif // MM_MACWINDOWORDER_H
