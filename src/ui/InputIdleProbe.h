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

#ifndef MM_INPUTIDLEPROBE_H
#define MM_INPUTIDLEPROBE_H

#include <QObject>

/**
 * @class InputIdleProbe
 * @brief One question to the system: has nobody used this computer for a while?
 *
 * Idle after watch()'s milliseconds without input, or at once while the
 * screen is locked where the platform says so; not idle again at the
 * person's return. An owned interface, since the platform services behind
 * the answer have no virtual seam a test double could hook into: one real
 * adapter per platform, an in-memory fake in the tests. **The adapter only
 * reports the fact**; IdleWatcher decides what it means. **Deliberately
 * never the keyboard's content, nor a hook on it**: what a probe watches
 * for the return is an unlock and the system's own idle time, which counts
 * the keyboard without saying a key. BeeBEEP becoming the active
 * application is a return too, as whoever knows it says (noteInput()).
 */
class InputIdleProbe : public QObject
{
  Q_OBJECT

public:
  using QObject::QObject;

  /** @brief True while nobody has used this computer for watch()'s time, or while its screen is locked. */
  [[nodiscard]] virtual bool isIdle() const = 0;

  /**
   * @brief Starts telling idleChanged() after idle_after_msecs without input; 0 stops, not idle.
   *
   * A new time restarts the wait from the last input the system knows.
   */
  virtual void watch( qint64 idle_after_msecs ) = 0;

  /** @brief The person is here, as something else knows (BeeBEEP made active): not idle, the wait starts again from now. */
  virtual void noteInput() = 0;

signals:
  /** @brief isIdle() changed. */
  void idleChanged();
};

#endif // MM_INPUTIDLEPROBE_H
