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

#ifndef MM_MACINPUTIDLEPROBE_H
#define MM_MACINPUTIDLEPROBE_H

#include "InputIdleProbe.h"

#include <QElapsedTimer>
#include <QTimer>

/**
 * @class MacInputIdleProbe
 * @brief macOS: idle after the system's own time without input, or at once while the screen is locked.
 *
 * **One deadline while in use, never a poll**: the system says how long ago
 * the last input was (CGEventSourceSecondsSinceLastEventType()), the timer
 * is set for what is left of the wait, and at the deadline it is asked
 * again -- idle if nothing came since, else a new deadline. **The return,
 * without an event monitor**: only while idle, and not locked, the same
 * question every c_returnPollMsecs. The time without input only grows until
 * an input starts it again, so a shorter one than the last answer is the
 * return, by the keyboard, the mouse or the trackpad, in whatever program.
 * **Deliberately no global NSEvent monitor**: for the keyboard it needs the
 * person's permission to read every key, and for the mouse alone it would
 * leave who comes back typing Away. The system says when, never what, and
 * asks no permission. BeeBEEP made active (noteInput()) and an unlock end
 * it at once.
 *
 * **The screen lock by the system's distributed notifications**, with the
 * state it had at the start: idle at once, whatever is pressed then, the
 * password too, until the unlock. **Deliberately here, not a
 * SessionActivityProbe of macOS**: that one would also put every window
 * away on lock. The header carries no system type; the implementation is
 * compiled on macOS only.
 */
class MacInputIdleProbe : public InputIdleProbe
{
  Q_OBJECT

public:
  /** How often, while idle and only then, the system is asked for a new input. */
  static constexpr int c_returnPollMsecs = 2000;

  /** @brief Hears the screen's lock from here on, idle at once if it is locked now; on the main thread, whose run loop brings it. */
  explicit MacInputIdleProbe( QObject* parent = nullptr );
  ~MacInputIdleProbe() override;
  MacInputIdleProbe( const MacInputIdleProbe& ) = delete;
  MacInputIdleProbe& operator=( const MacInputIdleProbe& ) = delete;

  [[nodiscard]] bool isIdle() const override;
  void watch( qint64 idle_after_msecs ) override;
  void noteInput() override;

  /** @brief The screen was locked or unlocked: what the system's notification calls, and a test. */
  void setScreenLocked( bool locked );

  /** @brief True while the system is asked again and again for the return: only while idle and not locked. */
  [[nodiscard]] bool isWaitingForTheReturn() const noexcept;

protected:
  /** @brief What sees the session's state now: ask_the_session false starts unlocked, whatever the session is (a test's). */
  MacInputIdleProbe( bool ask_the_session, QObject* parent );

  /** @brief Milliseconds since the last input, as the system counts them. A test's own, where nobody touches anything. */
  [[nodiscard]] virtual qint64 systemMsecsSinceInput() const;

private:
  /** @brief Milliseconds since the last input: the system's, or noteInput()'s if later. */
  [[nodiscard]] qint64 msecsSinceInput() const;

  /** @brief Idle now, or the deadline set for when it would be. */
  void arm();

  void becomeIdle( const char* why );
  void becomeInUse( const char* why );
  /** @brief One question while idle: less time without input than at the last one is the return. */
  void lookForTheReturn();

  QTimer m_deadline;
  QTimer m_returnPoll;
  qint64 m_idleAfterMsecs{ 0 };
  /** Since the last noteInput() or unlock; invalid before the first. */
  QElapsedTimer m_notedInput;
  /** systemMsecsSinceInput() at the last question while idle. */
  qint64 m_lastMsecsSinceInput{ 0 };
  bool m_idle{ false };
  bool m_locked{ false };
};

#endif // MM_MACINPUTIDLEPROBE_H
