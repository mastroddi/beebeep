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

#ifndef MM_MUTTERINPUTIDLEPROBE_H
#define MM_MUTTERINPUTIDLEPROBE_H

#include "InputIdleProbe.h"

#include <QDBusConnection>
#include <QSet>
#include <QVariant>

#include <functional>

/**
 * @class MutterInputIdleProbe
 * @brief GNOME (X11 and Wayland alike): idle after the wait without input, told by Mutter's own IdleMonitor.
 *
 * **Events, never a poll, and no timer of ours**: `AddIdleWatch( wait )`
 * makes Mutter send `WatchFired` each time the person has left the
 * computer alone that long, measured from the last input Mutter saw;
 * only while idle, `AddUserActiveWatch()` makes it send `WatchFired` once
 * at the next input, mouse or keyboard -- Mutter's own reading, so
 * BeeBEEP watches no device itself. **The screen lock is not read
 * here**: FreedesktopSessionProbe already gives it to IdleWatcher.
 *
 * **Deliberately never a blocking call**: each one is sent and its answer
 * handled when it comes, so a Mutter slow at login never holds the
 * window. A `WatchFired` can come before the answer naming its watch:
 * the id is kept until then (m_firedEarly). An answer for a wait that
 * changed meanwhile, or for an input watch no longer wanted, is given
 * back. An answer that never comes (c_callTimeoutMsecs) or an error is
 * said once and leaves the probe never idle.
 *
 * Where Mutter is not on the session bus (KDE Plasma, XFCE and the rest),
 * the bus answers the first call with ServiceUnknown: said once, and the
 * probe is never idle -- there only the lock says Away. Each new wait asks
 * again, so a Mutter that comes later is followed.
 */
class MutterInputIdleProbe : public InputIdleProbe
{
  Q_OBJECT

public:
  /**
   * @brief Follows Mutter's IdleMonitor on session_bus; never idle until watch() gives a wait.
   * @param session_bus The session bus, Mutter's (a test hands a private one).
   * @param parent Optional QObject parent.
   */
  explicit MutterInputIdleProbe( const QDBusConnection& session_bus, QObject* parent = nullptr );
  ~MutterInputIdleProbe() override;
  MutterInputIdleProbe( const MutterInputIdleProbe& ) = delete;
  MutterInputIdleProbe& operator=( const MutterInputIdleProbe& ) = delete;

  [[nodiscard]] bool isIdle() const override;
  void watch( qint64 idle_after_msecs ) override;
  void noteInput() override;

  /** @brief True while a watch for the next input is armed with Mutter: only while idle. */
  [[nodiscard]] bool isWatchingForInput() const noexcept;

private slots:
  /** @brief Mutter's `WatchFired( id )`: the idle watch (idle now) or the input watch (the person is back). */
  void onWatchFired( uint watch_id );

private:
  /**
   * @brief Sends method with arguments to the IdleMonitor; on_answer gets the first value of its answer, an invalid
   *        QVariant when it failed or never came (said once a run).
   */
  void call( const QString& method, const QVariantList& arguments, std::function<void( const QVariant& )> on_answer );

  /** @brief Asks Mutter for a watch of the next input, if not armed or asked yet. */
  void watchForInput();

  /** @brief Gives back the watch with that id, if any, and sets it to 0. */
  void removeWatch( uint& watch_id );

  /** @brief True once, and forgets it, when Mutter fired watch_id before its answer named it. */
  bool takeFiredEarly( uint watch_id );

  void becomeIdle( const char* why );
  void becomeInUse( const char* why );

  QDBusConnection m_bus;
  qint64 m_idleAfterMsecs{ 0 };
  /** Each watch() a new one: an answer for an older wait is stale. */
  quint64 m_waitGeneration{ 0 };
  /** Mutter's id of the idle watch, 0 none. */
  uint m_idleWatchId{ 0 };
  /** Mutter's id of the next-input watch, 0 none. */
  uint m_inputWatchId{ 0 };
  /** An input watch asked and not answered yet. */
  bool m_isInputWatchAsked{ false };
  /** Calls sent and not answered: m_firedEarly is emptied when none is left. */
  int m_callsInFlight{ 0 };
  /** Ids Mutter fired before the answer naming them came. */
  QSet<uint> m_firedEarly;
  bool m_idle{ false };
  bool m_isCallFailureSaid{ false };
};

#endif // MM_MUTTERINPUTIDLEPROBE_H
