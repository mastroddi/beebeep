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



#ifndef MM_ANDROIDEXITREASON_H
#define MM_ANDROIDEXITREASON_H

#include <QString>

/**
 * @class AndroidExitReason
 * @brief How BeeBEEP's previous process ended on Android, read once at the start from the system's record (the Java class BeeExitReason).
 *
 * **Why it is read at all**: nothing restarts BeeBEEP after its process
 * dies -- its foreground service is not sticky, and only the activity
 * starts Qt -- so a process killed while it ran in the background left
 * the person unreachable until they opened it again. Main logs this line
 * and hands it to Core (Core::setPreviousExitReason(), network_stats'
 * `previousExit`), so a phone's run says whether, and why, it happened.
 */
class AndroidExitReason
{
public:
  AndroidExitReason() = delete;

  /** @brief One English line -- the reason, its status, the process's importance, the time -- or an empty string before Android 11 or with no record. */
  [[nodiscard]] static QString previous();
};

#endif // MM_ANDROIDEXITREASON_H
