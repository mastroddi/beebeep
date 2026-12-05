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
 * **One deadline, never a poll**: GetLastInputInfo() says when the person
 * last used the computer, the timer is set for that moment plus the
 * wait, and at the deadline it is read again -- idle if nothing came
 * since, else a new deadline. **The return, without a keyboard hook**:
 * only while idle, raw input from the mouse (`RIDEV_INPUTSINK`, usage
 * page 1, usage 2) is registered on a message-only window of its own and
 * the first message ends it, then removed; an unlock ends it too, and
 * BeeBEEP made active (noteInput()). A key pressed in another
 * application alone does not -- the trade for never watching the
 * keyboard. **The screen lock by WTS** (`WM_WTSSESSION_CHANGE`, this
 * session only): Away at once at `WTS_SESSION_LOCK`, back at
 * `WTS_SESSION_UNLOCK`. **Deliberately here, not a SessionActivityProbe
 * of Windows**: that one would also put every window away on lock, a
 * change of its own. The header carries no Windows type; the
 * implementation is compiled on Windows only.
 */
class WindowsInputIdleProbe : public InputIdleProbe
{
  Q_OBJECT

public:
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

  /** @brief True while the mouse's raw input is registered: only while idle. */
  [[nodiscard]] bool isWatchingTheMouse() const noexcept;

private:
  /** @brief Handles one message of its window; false lets the default procedure run. */
  bool handleMessage( unsigned int message, quintptr w_param );

  /** @brief Milliseconds since the last input: the system's, or noteInput()'s if later. */
  [[nodiscard]] qint64 msecsSinceInput() const;

  /** @brief Idle now, or the deadline set for when it would be. */
  void arm();

  void becomeIdle( const char* why );
  void becomeInUse( const char* why );
  void watchTheMouse( bool on );

  void* mp_windowHandle{ nullptr };
  QTimer m_deadline;
  qint64 m_idleAfterMsecs{ 0 };
  /** GetTickCount64() at the last noteInput(), 0 never. */
  quint64 m_notedInputTick{ 0 };
  bool m_idle{ false };
  bool m_locked{ false };
  bool m_watchingTheMouse{ false };
};

#endif // MM_WINDOWSINPUTIDLEPROBE_H
