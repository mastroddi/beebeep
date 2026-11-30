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

#ifndef MM_SYSTEMPOWERWATCHER_H
#define MM_SYSTEMPOWERWATCHER_H

#include <QObject>
#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
#include <QDBusConnection>
#include <QDBusUnixFileDescriptor>
#endif

#include <functional>
#include <memory>

class SystemEventWindow;
class WorkspaceWakeObserver;

/**
 * @class SystemPowerWatcher
 * @brief Reports real OS-level suspend/resume on desktop platforms.
 *
 * `Qt::ApplicationState` (see `onApplicationStateChanged()` in `src/app/Main.cpp`)
 * does not carry this information on desktop -- `Qt::ApplicationSuspended`
 * is essentially never delivered there, since desktop OSes don't suspend a
 * process the way mobile OSes do. Real system sleep/hibernate needs a
 * separate, native, per-platform mechanism instead:
 *
 *  - Windows: `WM_POWERBROADCAST` (`PBT_APMSUSPEND`, `PBT_APMRESUMEAUTOMATIC`,
 *    `PBT_APMRESUMESUSPEND`), received by a `SystemEventWindow` of its own
 *    -- a hidden top-level window, since a headless process has no other
 *    window a broadcast could reach.
 *    **Both resume messages are handled, collapsed into one
 *    systemResumed()**: `PBT_APMRESUMEAUTOMATIC` comes on every resume
 *    (wake timer, Wake-on-LAN, Modern Standby), `PBT_APMRESUMESUSPEND`
 *    only after it and only when user input woke the system. As in the old
 *    generation's `m_isInSleepMode`, a resume counts only after a suspend,
 *    and a suspend only once.
 *  - macOS: an IOKit `IORegisterForSystemPower` callback, added as a source
 *    on the current `CFRunLoop` (which is the same run loop Qt's own event
 *    loop already drives on this platform). The callback receives `this`
 *    back as its refCon, so no global/static state is needed to dispatch
 *    it to the right instance.
 *  - Linux: `systemd-logind`'s D-Bus `PrepareForSleep(bool)` signal on
 *    `org.freedesktop.login1.Manager` -- the mechanism every major desktop
 *    environment already goes through, replacing this project's own
 *    earlier `SIGTSTP`/`SIGCONT` job-control-signal proxy for the same
 *    idea, which was never a real system-sleep indicator to begin with.
 *
 * Deliberately one file with a platform-guarded implementation (mirroring
 * `ShutdownSignalHandler`), not a `_win.cpp`/`_mac.cpp`/`_linux.cpp` split
 * like `LocalIdentity`: some translation unit must exist on every platform,
 * Android/iOS included, for a `SystemPowerWatcher` member's destructor to
 * link, and mobile's own lifecycle is handled separately anyway (through
 * `Qt::ApplicationState`, not an OS "sleep" concept that does not apply to
 * phones the same way) -- so this class is a harmless no-op there.
 *
 * **The sleep waits for the hold only, never cancels**: the persistence
 * model commits incrementally at runtime, so nothing large is flushed
 * before sleep. What must leave first is one datagram, the Bye that tells
 * the peers at once instead of at their lease's expiry: setSuspendHold()
 * runs on the way down, before the system is let go -- inside
 * `PBT_APMSUSPEND`'s handler on Windows (about two seconds allowed),
 * before `IOAllowPowerChange` on macOS (up to thirty), and on Linux under
 * a logind **delay** inhibitor ("BeeBEEP", "telling the network it is
 * leaving"), taken while a hold is set, released once it returns, taken
 * again at the resume; logind's own `InhibitDelayMaxSec` caps it anyway.
 * A refused inhibitor (no system bus, a sandbox, a policy) is logged once
 * and never asked for again: the sleep then goes as it always went, the
 * Bye racing it.
 */
class SystemPowerWatcher : public QObject
{
  Q_OBJECT

public:
  /**
   * @param p_system_event_window Windows only: the process's one hidden
   * window, not owned, must outlive this object. Null: this watcher
   * creates a window of its own (tests, or a caller with no window to
   * share). Ignored on every other platform.
   * @param parent Optional QObject parent.
   */
  explicit SystemPowerWatcher( SystemEventWindow* p_system_event_window = nullptr, QObject* parent = nullptr );

#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
  /**
   * @brief Linux: PrepareForSleep taken from @p signal_bus, and only when logind's own name sent it.
   *
   * The default constructor passes the system bus. A test passes a
   * session-bus connection of its own and owns logind's name there itself,
   * so it never sends on the system bus, where every running BeeBEEP
   * would take its signal for logind's. logind's delay inhibitor is always
   * asked for on the system bus.
   */
  explicit SystemPowerWatcher( const QDBusConnection& signal_bus, QObject* parent = nullptr );
#endif

  ~SystemPowerWatcher() override;

  SystemPowerWatcher( const SystemPowerWatcher& ) = delete;
  SystemPowerWatcher& operator=( const SystemPowerWatcher& ) = delete;

  /**
   * @brief Sets what runs, on this object's thread, when the system is
   * about to sleep and before it is let go: the one place where the
   * process may hold the sleep up.
   *
   * It runs before systemSuspending() is emitted. It must bound its own
   * wait: the system gives a few seconds at most. Empty: nothing held
   * (and on Linux the delay inhibitor released).
   */
  void setSuspendHold( std::function<void()> hold );

#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
  /** @brief True while logind's delay inhibitor is held. */
  [[nodiscard]] bool holdsSleepInhibitor() const noexcept { return m_sleepInhibitor.isValid(); }
#endif

#if defined( Q_OS_WIN )
  /** @brief The `HWND` of its hidden window, as an integer: a test sends `WM_POWERBROADCAST` there, as Windows itself would. */
  [[nodiscard]] quintptr nativeWindowHandle() const noexcept;
#endif

signals:
  /** @brief Emitted once the OS reports the system is about to suspend/sleep, after the hold (setSuspendHold()) returned. */
  void systemSuspending();

  /** @brief Emitted once the OS reports the system has resumed from suspend/sleep. */
  void systemResumed();

  /**
   * @brief A second witness that the machine woke (macOS: WorkspaceWakeObserver), whatever the resume did; source names it.
   *
   * Not a resume: whoever listens resumes only when systemResumed() is
   * still missing. Never emitted on the other platforms.
   */
  void wakeObserved( const QString& source );

#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
private slots:
  void onPrepareForSleep( bool is_about_to_sleep );
#endif

private:
  /** @brief Runs the hold, if one is set. */
  void runSuspendHold();

#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
  /** @brief Asks logind for the delay inhibitor, unless it is held or was once refused. */
  void takeSleepInhibitor();
#endif

  std::function<void()> m_suspendHold; /**< See setSuspendHold(). */

#if defined( Q_OS_WIN )
  /** @brief Runs the hold and emits systemSuspending(), unless already suspended. */
  void onPowerSuspending();

  /** @brief Emits systemResumed() only if suspended: the second of the two resume messages finds it already resumed. */
  void onPowerResumed( const char* resume_kind );

  std::unique_ptr<SystemEventWindow> mp_ownedSystemEventWindow; /**< Only when none was injected. */
  SystemEventWindow* mp_systemEventWindow = nullptr;             /**< The injected window, or mp_ownedSystemEventWindow. */
  bool m_isSuspended = false; /**< Between a suspend and the first resume message after it. */
#elif defined( Q_OS_MACOS ) && !defined( Q_OS_IOS )
  /** @brief IOServiceInterestCallback; static since a C callback cannot carry an implicit `this`. refCon carries the instance instead. */
  static void handlePowerMessage( void* ref_con, unsigned int service, unsigned int message_type, void* message_argument );

  unsigned int m_ioRootPort = 0;                 /**< io_connect_t: reference to the root power domain IOService. */
  struct IONotificationPort* mp_notifyPort = nullptr; /**< IONotificationPortRef, deregistered on destruction. */
  unsigned int m_notifierObject = 0;             /**< io_object_t: the registered notifier, released on destruction. */
  std::unique_ptr<WorkspaceWakeObserver> mp_workspaceWakeObserver; /**< NSWorkspace's wake notifications, re-emitted as wakeObserved(). */
#elif defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
  QDBusConnection m_signalBus;              /**< Where PrepareForSleep is matched: the system bus but in tests. */
  QDBusUnixFileDescriptor m_sleepInhibitor; /**< logind's delay inhibitor: the sleep waits while it is open. */
  bool m_sleepInhibitorRefused = false;     /**< Refused once: never asked for again. */
#endif
};

#endif // MM_SYSTEMPOWERWATCHER_H
