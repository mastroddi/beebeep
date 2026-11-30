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

#ifndef MM_SYSTEMEVENTWINDOW_H
#define MM_SYSTEMEVENTWINDOW_H

#include <QAbstractNativeEventFilter>
#include <QObject>

/**
 * @class SystemEventWindow
 * @brief Windows only: a hidden top-level native window receiving the OS lifecycle broadcasts and turning them into signals.
 *
 * `WM_POWERBROADCAST` (and, later, `WM_QUERYENDSESSION`/`WM_ENDSESSION` and
 * `WM_WTSSESSION_CHANGE`) is broadcast to **top-level windows only**. The
 * GUI has one, but `beebeep --no-gui` (the `minimal` QPA) and
 * `beebeep-relay` (`QCoreApplication`) own none -- Qt's event dispatcher
 * only creates a message-only (`HWND_MESSAGE`) window, which receives no
 * broadcast -- so a native event filter never saw a suspend there.
 *
 * **Deliberately one window of our own, in every mode**: the GUI,
 * `--no-gui` and the relay take the same path, independent of when the
 * QML window exists, and a message reaches us exactly once however many
 * Qt top-level windows are open. No `QWindow` is involved: the window is
 * created with the Win32 API on the calling (main) thread, whose
 * `QEventDispatcherWin32` already pumps every window of that thread, so
 * nothing else has to drive it.
 *
 * **Deliberately a real top-level window, not `HWND_MESSAGE`**: a
 * message-only window is exactly what misses the broadcasts. It is never
 * shown, and `WS_EX_TOOLWINDOW` keeps it out of Alt+Tab anyway.
 *
 * **`WM_CLOSE` is swallowed, and reported**: `taskkill` without `/F` posts
 * it to every top-level window, and the default window procedure would
 * destroy this one, silently ending every later notification;
 * closeRequested() lets the owner turn it into a clean quit instead.
 *
 * **Never holds a session end back** (the old generation sometimes
 * blocked shutdown): `WM_QUERYENDSESSION` is always answered TRUE at
 * once, and nothing ends there -- another application may still refuse
 * the query, or the person cancel on Windows' screen, and the session
 * goes on (`WM_ENDSESSION` with wParam FALSE, sessionEndCancelled()).
 * **Deliberately the teardown waits for `WM_ENDSESSION` TRUE**, as
 * Microsoft asks ("defer any cleanup operations until it receives the
 * WM_ENDSESSION message"): sessionEnding() is emitted from inside it, and
 * the session may end any time after it returns, so a connected slot
 * runs synchronously, within a short budget, never shows UI and never
 * waits without a timeout.
 *
 * **Every top-level window of the process gets `WM_ENDSESSION`**, Qt's
 * own included, in no stated order -- and Qt's handler on its windows
 * emits `aboutToQuit()` and quits. A native event filter on the
 * application sees it on Qt's windows before Qt's handler runs, so the
 * first window reached, whichever it is, emits sessionEnding(); a
 * receiver dedups the later ones.
 *
 * The header carries no Windows type (the handle is a `quintptr`), so it
 * can be included anywhere; the implementation is compiled on Windows only.
 */
class SystemEventWindow : public QObject, public QAbstractNativeEventFilter
{
  Q_OBJECT
public:
  /** @brief Creates the hidden window; must run on the thread whose event loop will serve it (the main thread). */
  explicit SystemEventWindow( QObject* parent = nullptr );
  ~SystemEventWindow() override;

  SystemEventWindow( const SystemEventWindow& ) = delete;
  SystemEventWindow& operator=( const SystemEventWindow& ) = delete;

  /** @brief False only if the window could not be created (already logged); no signal is ever emitted then. */
  [[nodiscard]] bool isValid() const noexcept;

  /** @brief The native `HWND`, as an integer: what a test sends messages to, the way Windows itself would. */
  [[nodiscard]] quintptr nativeHandle() const noexcept;

  /**
   * @brief The application-wide filter: a `WM_ENDSESSION` on one of Qt's own windows is handled as if it reached this one.
   *
   * Always returns false: Qt's own handling of the message goes on.
   */
  bool nativeEventFilter( const QByteArray& event_type, void* message, qintptr* result ) override;

signals:
  /** @brief `PBT_APMSUSPEND`: the system is about to suspend. */
  void powerSuspending();

  /** @brief `PBT_APMRESUMEAUTOMATIC`: the system resumed, sent on every resume whatever woke it. */
  void powerResumedAutomatically();

  /** @brief `PBT_APMRESUMESUSPEND`: the resume was triggered by user input; follows powerResumedAutomatically(). */
  void powerResumedByUser();

  /** @brief `WM_CLOSE` (e.g. `taskkill` without `/F`); the window itself stays alive. */
  void closeRequested();

  /**
   * @brief `WM_QUERYENDSESSION`: Windows asks whether the session may end; answered TRUE right after, and nothing ends yet.
   * @param close_app `ENDSESSION_CLOSEAPP`: only this application is asked to close (Restart Manager, an installer updating it).
   */
  void sessionEndQueried( bool close_app );

  /** @brief `WM_ENDSESSION` with wParam FALSE: the session end was refused or cancelled, and the session goes on. */
  void sessionEndCancelled();

  /**
   * @brief `WM_ENDSESSION` with wParam TRUE: the session really ends, with or without a query before it.
   *
   * Emitted synchronously from inside the message, so a connected slot
   * finishes before Windows goes on (see the class comment for its limits).
   * Emitted again for each further window the message reaches (Qt's,
   * through nativeEventFilter()): a receiver must tolerate the repeats.
   * @param close_app `ENDSESSION_CLOSEAPP`: only this application is asked to close (Restart Manager, an installer updating it).
   */
  void sessionEnding( bool close_app );

private:
  /**
   * @brief Handles one message for this instance; returns false to let the default window procedure run.
   *
   * Called by the window procedure, a captureless lambda in the constructor
   * (a Win32 window procedure is a plain C function pointer): the instance
   * travels through `CreateWindowExW()`'s `lpParam` into the window's
   * `GWLP_USERDATA`, never through global state.
   */
  [[nodiscard]] bool handleMessage( unsigned int message, quintptr w_param, qintptr l_param, qintptr* result );

  /** @brief `WM_ENDSESSION`, on this window or another: sessionEnding() when the session really ends, sessionEndCancelled() otherwise. */
  void onEndSession( bool ending, qintptr l_param );

  void* mp_windowHandle = nullptr; /**< HWND, owned: destroyed in the destructor. */
};

#endif // MM_SYSTEMEVENTWINDOW_H
