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

#ifndef MM_SHUTDOWNSIGNALHANDLER_H
#define MM_SHUTDOWNSIGNALHANDLER_H

#include <QObject>

#if defined( Q_OS_UNIX )
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#endif

class QSocketNotifier;
class SystemEventWindow;

/**
 * @class ShutdownSignalHandler
 * @brief Delivers the OS's requests to terminate -- SIGINT/SIGTERM, and on Windows Ctrl+C, a console closed, `WM_CLOSE` and the session ending -- to Qt's event loop as safe signals.
 *
 * A POSIX signal handler runs in a restricted context where calling into Qt
 * -- or any other non-reentrant C++ code -- is undefined behavior. This
 * class uses Qt's own documented "self-pipe" pattern instead: the OS-level
 * handler only does the one genuinely async-signal-safe thing available to
 * it (write() one byte to a socketpair()), and a QSocketNotifier watching
 * the read end wakes the event loop to emit quitRequested() from ordinary,
 * safe Qt code.
 *
 * Connecting quitRequested() to QCoreApplication::quit() is enough to get a
 * clean shutdown once exec() is running: this codebase's RAII ownership
 * chain already tears everything down correctly once exec() returns -- this
 * class only exists to make sure that chain actually gets a chance to run on
 * SIGINT/SIGTERM instead of the process dying on the spot with no
 * destructors called at all.
 *
 * **A signal during startup is remembered, not just emitted**: the handler
 * is installed long before exec() starts, and any nested event loop in
 * between (QtKeychainSecretStore's own D-Bus wait, for one) delivers
 * quitRequested() right away -- where QCoreApplication::quit() does
 * nothing at all, because no application event loop is running yet.
 * signalReceived() lets the composition root see that and quit as soon as
 * exec() starts. quitRequested() is emitted for every signal, not only the
 * first, so a second Ctrl+C is never swallowed either.
 *
 * **Windows**, where there are no such signals:
 *  - `SetConsoleCtrlHandler()` for `CTRL_C_EVENT`, `CTRL_BREAK_EVENT` and
 *    `CTRL_CLOSE_EVENT` -- only `beebeep-relay` is a console program, the
 *    `beebeep` executable is `WIN32_EXECUTABLE` and never has a console.
 *    The handler runs on a thread the system creates: it only queues the
 *    quit to this object's thread. **For `CTRL_CLOSE_EVENT` it then waits**
 *    (at most `c_consoleCloseWaitMsecs`) until this object is destroyed --
 *    the composition root destroys it after CoreServices -- because
 *    Windows ends the process as soon as the handler returns.
 *    `CTRL_LOGOFF_EVENT`/`CTRL_SHUTDOWN_EVENT` never reach a process that
 *    loaded `user32.dll`, which Qt always does: the window below covers
 *    them.
 *  - The injected SystemEventWindow: `WM_CLOSE` (`taskkill` without `/F`)
 *    becomes quitRequested(), and the session really ending
 *    (`WM_ENDSESSION` TRUE, not the query before it) becomes
 *    sessionEnding(), once.
 *
 * **A signal the main thread never takes ends the process** (Unix: Linux
 * and macOS run this same code): a main thread blocked for good -- in an
 * X server's reply, as a start on a session already away once was --
 * never reads the self-pipe, and SIGTERM did nothing. A watchdog thread
 * hears every signal through a pipe of its own; if the main thread has
 * not taken the request within quitTakeWaitMsecs() (10 s), it logs one
 * warning naming the main thread's stage (MainThreadStage) and ends the
 * process with a clean quit's exit code. **Only until the request is
 * taken**: once the event loop has read it, the clean quit lasts as long
 * as it needs (a long secure delete is never cut). **Deliberately no
 * teardown on that path**: the thread that would run it is the one not
 * answering; the run's marker stays, so the next start says this run did
 * not end, which is true. Core's thread is not stopped first: SQLite
 * rolls back a transaction left open.
 *
 * Signal and console-control handling is inherently process-wide OS
 * state, unlike anything else in this codebase: constructing a second
 * instance while one already exists is a programming error (asserted in
 * debug builds), which is why the plumbing needs file-scope static storage
 * despite the project's no-singleton convention.
 */
class ShutdownSignalHandler : public QObject
{
  Q_OBJECT

public:
  /**
   * @param p_system_event_window Windows only, may be null: the hidden window whose `WM_CLOSE` and session end
   * this handler turns into signals. Not owned; must outlive this object.
   * @param parent Optional QObject parent.
   */
  explicit ShutdownSignalHandler( SystemEventWindow* p_system_event_window = nullptr, QObject* parent = nullptr );
  ~ShutdownSignalHandler() override;

  ShutdownSignalHandler( const ShutdownSignalHandler& ) = delete;
  ShutdownSignalHandler& operator=( const ShutdownSignalHandler& ) = delete;

  /**
   * @brief Whether SIGINT or SIGTERM has been delivered through the event loop since construction.
   *
   * Checked right before QCoreApplication::exec(): a quitRequested() emitted
   * earlier went to a QCoreApplication::quit() that had no event loop to
   * stop.
   */
  [[nodiscard]] bool signalReceived() const noexcept;

  /**
   * @brief Whether a request to terminate has arrived, even one the event loop has not delivered yet (SIGINT/SIGTERM, a console's Ctrl+C or close).
   *
   * For a thread blocked outside its event loop -- the start's patient
   * wait for Core's build -- where the self-pipe's notifier cannot fire:
   * the OS-level handler sets a flag of its own, read here. A `WM_CLOSE`
   * or the session's end come through the hidden window's messages, so
   * only signalReceived() sees them.
   */
  [[nodiscard]] bool signalArrived() const noexcept;

  /** @brief Unix: how long the main thread has to take a signal's request before the process ends; 10 s unless a test sets less. */
  [[nodiscard]] int quitTakeWaitMsecs() const noexcept;

  /** @brief Unix, the tests' own: another wait than the 10 s; read at the next signal. */
  void setQuitTakeWaitMsecs( int msecs ) noexcept;

signals:
  /**
   * @brief Emitted from the Qt event loop each time SIGINT or SIGTERM is received (on Windows: Ctrl+C, Ctrl+Break, the console closed, `WM_CLOSE`).
   */
  void quitRequested();

  /**
   * @brief Windows only: the session is ending (logoff, shutdown, or the Restart Manager closing this application).
   *
   * Emitted once, synchronously from inside the first `WM_ENDSESSION`
   * with wParam TRUE, never from the query: a session end refused or
   * cancelled leaves BeeBEEP running. **The connected slot must do the
   * essential teardown right there**, since the session may end as soon
   * as the message returns, and must follow SystemEventWindow's rules --
   * no UI, no unbounded wait.
   * @param close_app Only this application is asked to close (`ENDSESSION_CLOSEAPP`).
   */
  void sessionEnding( bool close_app );

private slots:
  void onSignalPipeReadyRead();
#if defined( Q_OS_WIN )
  /** @brief Queued here by the console control handler, which runs on a thread of its own; invoked by name, hence a slot. */
  void onConsoleControlEvent();
#endif

private:
  /** @brief The one path every quit request takes on the event loop: remembers it for signalReceived(), then emits quitRequested(). */
  void requestQuit( const char* reason );

#if defined( Q_OS_UNIX )
  /** @brief The watchdog thread: waits for a signal, then for the main thread to take it; ends the process if it does not in time. */
  void watchQuitTaken();
#endif

#if defined( Q_OS_WIN )
  /** @brief Windows asked whether the session may end: remembered and logged, nothing stopped. */
  void onSessionEndQueried( bool close_app );

  /** @brief The session end was refused or cancelled: the query forgotten, logged once; BeeBEEP runs on. */
  void onSessionEndCancelled();

  /** @brief The session really ends: emits sessionEnding() the first time only. */
  void onSessionEnding( bool close_app );

  bool m_sessionEndQueried = false;
  bool m_sessionEnding = false;
#endif
  QSocketNotifier* mp_notifier = nullptr;
  bool m_signalReceived = false;
#if defined( Q_OS_UNIX )
  std::mutex m_watchMutex;
  std::condition_variable m_watchChanged;
  bool m_quitTaken = false;     ///< Under m_watchMutex: the event loop read a signal's request; no deadline from then on
  bool m_watchStopping = false; ///< Under m_watchMutex: the destructor runs, the watchdog ends
  std::atomic<int> m_quitTakeWaitMsecs;
  std::thread m_watchdog;
#endif
};

#endif // MM_SHUTDOWNSIGNALHANDLER_H
