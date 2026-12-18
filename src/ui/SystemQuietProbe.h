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

#ifndef MM_SYSTEMQUIETPROBE_H
#define MM_SYSTEMQUIETPROBE_H

/**
 * @class SystemQuietProbe
 * @brief One question to the system before BeeBEEP makes a sound: has the person asked for quiet?
 *
 * An owned interface, since the platform APIs behind the answer (the
 * desktop's do-not-disturb, the focus state) have no virtual seam to hook
 * a test double into: one real adapter per platform, an in-memory fake in
 * the tests. **The adapter only reports the fact**; NotificationSound
 * decides what to do with it. A platform with nothing to read has no
 * adapter at all: NotificationSound then treats it as never quiet, and the
 * system's own do-not-disturb still hides the notification itself.
 */
class SystemQuietProbe
{
public:
  SystemQuietProbe() = default;
  virtual ~SystemQuietProbe() = default;
  SystemQuietProbe( const SystemQuietProbe& ) = delete;
  SystemQuietProbe& operator=( const SystemQuietProbe& ) = delete;
  SystemQuietProbe( SystemQuietProbe&& ) = delete;
  SystemQuietProbe& operator=( SystemQuietProbe&& ) = delete;

  /**
   * @brief Whether the system says no sound now -- do-not-disturb, a focus mode, a presentation.
   *
   * Asked right before each sound, on the GUI thread: never blocks. Not
   * const, so an adapter may refresh a cached answer.
   */
  [[nodiscard]] virtual bool isQuiet() = 0;

  /**
   * @brief Whether nobody can be looking: the session locked, its screen saver, another user's session on the screen.
   *
   * Apart from isQuiet(), which is also true in front of a presentation:
   * what waits for the person's return asks this one. False where the
   * system's lock is known another way (SessionActivityWatcher, on Linux)
   * or not at all.
   */
  [[nodiscard]] virtual bool isPersonAway() { return false; }
};

#endif // MM_SYSTEMQUIETPROBE_H
