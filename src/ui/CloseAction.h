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


#ifndef MM_CLOSEACTION_H
#define MM_CLOSEACTION_H

#include <QtGlobal>

/**
 * @brief What the main window's own close button does on a computer.
 *
 * Written to the settings by name (CloseActionSetting), never by number;
 * the values are explicit all the same, append-only.
 */
enum class CloseAction : quint8
{
  Minimize = 0,   /**< Minimized to the taskbar: its button keeps the unread count and flashes. Windows' default. */
  HideInTray = 1, /**< Hidden in the system tray, minimized where the desktop has none. The default elsewhere. */
  Quit = 2,       /**< BeeBEEP quits. */
  NumCloseAction  /**< Sentinel one past the last value -- range check only. */
};

#endif // MM_CLOSEACTION_H
