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

#ifndef MM_SILENTTRAYBALLOON_H
#define MM_SILENTTRAYBALLOON_H

#include <QString>

/**
 * @class SilentTrayBalloon
 * @brief Windows only: the balloon of this process's QSystemTrayIcon, shown with Windows asked for no sound.
 *
 * QSystemTrayIcon::showMessage() never passes `NIIF_NOSOUND`, so its
 * balloon always plays Windows' notification sound and BeeBEEP's own beep
 * could only be added to it. Measured: the same balloon with the flag is
 * silent. So this sends what showMessage() sends -- the same tray icon,
 * title, text and ten seconds -- with the flag added; a click on it still
 * reaches Qt, and messageClicked() is unchanged.
 *
 * **BeeBEEP's own icon, not Windows' information mark** (a
 * message arriving while the window was put
 * away showed a blue "i" that said nothing of who wrote): the executable's
 * icon resource, large (`NIIF_USER | NIIF_LARGE_ICON`, `hBalloonIcon`);
 * where there is none (a test runner) the information mark as before.
 *
 * **It rests on two details of Qt's Windows tray icon** (Qt 6.12's
 * `qwindowssystemtrayicon.cpp`): the icon is number 0 of a hidden window
 * titled "QTrayIconMessageWindow", made on the thread that made the
 * QSystemTrayIcon. If a later Qt changes either, show() finds nothing and
 * answers false, and the caller shows the balloon through Qt as before,
 * with Windows' sound.
 */
class SilentTrayBalloon
{
public:
  SilentTrayBalloon() = delete;

  /**
   * @brief Shows title and text as the tray icon's balloon, silent; call on the thread that made the QSystemTrayIcon.
   * @return False when Qt's tray window is not found or Windows refuses: nothing was shown.
   */
  [[nodiscard]] static bool show( const QString& title, const QString& text );
};

#endif // MM_SILENTTRAYBALLOON_H
