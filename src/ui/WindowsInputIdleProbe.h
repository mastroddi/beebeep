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

#ifndef MM_WINDOWSINPUTIDLEPROBE_H
#define MM_WINDOWSINPUTIDLEPROBE_H

#include "InputIdleProbe.h"

#include <QTimer>

/**
 * @class WindowsInputIdleProbe
 * @brief Windows: idle after the system's own time without input, or at once while the session is locked.
 *
 * **One deadline while in use, never a poll**: GetLastInputInfo() says when
 * the person last used the computer, the timer is set for that moment plus
 * the wait, and at the deadline it is read again -- idle if nothing came
 * since, else a new deadline. **The return, without a keyboard hook**:
 * only while idle, and not locked, the same question every
 * c_returnPollMsecs. A last input other than the one known when it became
 * idle is the return, by the keyboard, the mouse or a touch, in whatever
 * program: the system says when, never what. **Compared for being another,
 * never for being later**: the system's tick has 32 bits and starts again
 * every 49 days. BeeBEEP made active (noteInput()) and an unlock end it at
 * once. **The screen lock by WTS** (`WM_WTSSESSION_CHANGE`, this
 * session only, on a message-only window of its own): Away at once at
 * `WTS_SESSION_LOCK`, whatever is pressed then, the password too, back at
 * `WTS_SESSION_UNLOCK`. **Deliberately here, not a SessionActivityProbe
 * of Windows**: that one would also put every window away on lock, a
 * change of its own. The header carries no Windows type; the
 * implementation is compiled on Windows only.
 */
class WindowsInputIdleProbe : public InputIdleProbe
{
  Q_OBJECT

public:
  /** How often, while idle and only then, the system is asked for a new input. */
  static constexpr int c_returnPollMsecs = 2000;

  /** @brief Milliseconds from one 32-bit tick of the system to a later one, right also where the count began again from 0 in between (every 49.7 days). */
  [[nodiscard]] static constexpr quint32 msecsBetween( quint32 earlier, quint32 later ) noexcept { return later - earlier; }

  /** @brief Creates its message-only window; must run on the main thread, whose event loop serves it. */
  explicit WindowsInputIdleProbe( QObject* parent = nullptr );
  ~WindowsInputIdleProbe() override;
  WindowsInputIdleProbe( const WindowsInputIdleProbe& ) = delete;
  WindowsInputIdleProbe& operator=( const WindowsInputIdleProbe& ) = delete;

  [[nodiscard]] bool isIdle() const override;
  void watch( qint64 idle_after_msecs ) override;
  void noteInput() override;

  /** @brief The native window, as an integer: what a test sends a session change to, as Windows would. */
  [[nodiscard]] quintptr nativeHandle() const noexcept;

  /** @brief True while the system is asked again and again for the return: only while idle and not locked. */
  [[nodiscard]] bool isWaitingForTheReturn() const noexcept;

protected:
  /** @brief The system's tick of the last input, 0 when it does not say. A test's own, where no key can be pressed. */
  [[nodiscard]] virtual quint32 lastInputTick() const;
  /** @brief The system's 32-bit tick now, the clock lastInputTick() is read on. */
  [[nodiscard]] virtual quint32 currentTick() const;

private:
  /** @brief Handles one message of its window; false lets the default procedure run. */
  bool handleMessage( unsigned int message, quintptr w_param );

  /** @brief Milliseconds since the last input: the system's, or noteInput()'s if later. */
  [[nodiscard]] qint64 msecsSinceInput() const;

  /** @brief Idle now, or the deadline set for when it would be. */
  void arm();

  void becomeIdle( const char* why );
  void becomeInUse( const char* why );
  /** @brief One question while idle: another input than the one it became idle at is the return. */
  void lookForTheReturn();

  void* mp_windowHandle{ nullptr };
  QTimer m_deadline;
  QTimer m_returnPoll;
  qint64 m_idleAfterMsecs{ 0 };
  /** GetTickCount64() at the last noteInput(), 0 never. */
  quint64 m_notedInputTick{ 0 };
  bool m_idle{ false };
  bool m_locked{ false };
  /** lastInputTick() as it became idle. */
  quint32 m_idleInputTick{ 0 };
};

#endif // MM_WINDOWSINPUTIDLEPROBE_H
