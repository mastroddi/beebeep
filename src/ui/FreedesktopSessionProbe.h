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

#ifndef MM_FREEDESKTOPSESSIONPROBE_H
#define MM_FREEDESKTOPSESSIONPROBE_H

#include "SessionActivityProbe.h"

#include <QDBusConnection>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

/**
 * @class FreedesktopSessionProbe
 * @brief The Linux desktop session's state, from systemd-logind and the screen saver.
 *
 * Four sources, because no single one is told by every desktop:
 * - **logind's `Active`** of this session (system bus): false while
 *   another session holds the seat -- a switch to another console or
 *   user, and the lock of a screen locker that runs on a console of its
 *   own (light-locker over LightDM);
 * - **logind's `LockedHint`**: true while the desktop's locker holds the
 *   screen (GNOME, KDE Plasma); a locker on its own console leaves it
 *   false;
 * - **logind's `Lock` and `Unlock`** signals: asked of the session, often
 *   the first word of a lock;
 * - **the screen saver's `ActiveChanged`** on the session bus
 *   (`org.freedesktop.ScreenSaver`, whoever owns the name): light-locker
 *   and the desktops' own screen savers say it.
 *
 * **Inactive on the earliest of them, active again only when all agree**:
 * a frame drawn after the screen has gone is what this probe exists to
 * prevent, a frame missed after the return costs nothing. **A `Lock`
 * alone is a request, not a fact**: it holds the session inactive until a
 * lasting source confirms it (then that source decides) or for
 * c_lockConfirmMsecs, after which the session is active again -- a
 * request no locker answered must not hide BeeBEEP from a person still
 * at the desk.
 *
 * logind's signals come from the session's own object path, never from
 * `.../session/auto`: the path is asked first (`GetSession("auto")`), then
 * followed. **Only the session this process draws on**: `auto` names the
 * user's graphical session even to a process drawing elsewhere (a test's
 * private X server, the offscreen platform), and the screen saver's
 * signal reaches every process of the user; so nothing is followed until
 * the session's `Display` is this process's X display (xcb) or the
 * session is Wayland's (wayland), and nothing ever on another platform.
 * **Never a blocking call, no auto-start**: the buses are read
 * asynchronously, and a service that is not running is not started to be
 * asked. With no logind only the screen saver is followed.
 */
class FreedesktopSessionProbe : public SessionActivityProbe
{
  Q_OBJECT

public:
  /**
   * @brief Asks logind for this session and follows it, and follows the screen saver.
   * @param system_bus The system bus, logind's (a test hands one that never connects).
   * @param session_bus The session bus, the screen saver's.
   * @param platform_name QGuiApplication::platformName(): "xcb" or "wayland..." draw on a session, any other never does.
   * @param x_display `DISPLAY`, compared with the session's own on xcb.
   * @param parent Optional QObject parent.
   */
  FreedesktopSessionProbe( const QDBusConnection& system_bus, const QDBusConnection& session_bus, const QString& platform_name, const QString& x_display,
                           QObject* parent = nullptr );

  [[nodiscard]] bool isActive() const override;
  [[nodiscard]] QString reason() const override;
  /** @brief True once logind's first read came, or showed no session of ours, or there is no logind, or c_firstReadMsecs passed. */
  [[nodiscard]] bool isSettled() const override;

  /** @brief The test's own: how long a `Lock` alone holds the session inactive (c_lockConfirmMsecs otherwise). */
  void setLockConfirmMsecs( int msecs );

private slots:
  /**
   * @brief logind's properties of this session changed: picks `Active` and `LockedHint` up.
   *
   * Slots, not only lambdas, so the tests can play logind's and the screen saver's side.
   */
  void onSessionPropertiesChanged( const QString& interface_name, const QVariantMap& changed_properties, const QStringList& invalidated_properties );

  /** @brief logind asked this session to lock. */
  void onLockRequested();

  /** @brief logind asked this session to unlock. */
  void onUnlockRequested();

  /** @brief The screen saver started (active) or stopped. */
  void onScreenSaverActiveChanged( bool active );

  /** @brief A `Lock` no lasting source confirmed in time: no longer counted. */
  void onLockUnconfirmed();

  /** @brief The session's properties read the first time: followed from now on if it is the one this process draws on, never otherwise. */
  void onSessionFirstRead( const QVariantMap& properties );

private:
  /** @brief Asks logind for this process's session path, then follows it. */
  void findSession();

  /** @brief Listens to the session at session_path, then reads its properties once. */
  void followSession( const QString& session_path );

  /** @brief Reads the session's properties: the first time (onSessionFirstRead()) and after an invalidation. */
  void readSession();

  /** @brief Whether the session that properties describe is the one this process draws on. */
  [[nodiscard]] bool isOurScreen( const QVariantMap& properties ) const;

  /** @brief Takes `Active` and `LockedHint` from properties, whichever it holds, deciding after each. */
  void takeSessionProperties( const QVariantMap& properties );

  /** @brief Applies the earliest-signal rule to the facts heard so far; reason names the fact that just changed. */
  void decide( const QString& reason );

  /** @brief The first answer is known (or no longer awaited): isSettled() true, settled() emitted, once. */
  void settle( const char* why );

  QDBusConnection m_systemBus;
  QDBusConnection m_sessionBus;
  QString m_platformName;
  QString m_xDisplay;
  QString m_sessionPath;
  bool m_drawsOnASession{ false };  ///< xcb or Wayland: a session's state can matter at all
  bool m_followed{ false };         ///< the facts below are heard: our session confirmed, or no logind to ask
  bool m_sessionRead{ false };      ///< the session's first read came
  bool m_sessionActive{ true };     ///< logind's `Active`
  bool m_lockedHint{ false };       ///< logind's `LockedHint`
  bool m_lockRequested{ false };    ///< a `Lock` not yet confirmed nor taken back
  bool m_screenSaverActive{ false };
  bool m_active{ true };
  bool m_settled{ true };           ///< false only while logind's first answer is awaited
  QString m_reason;
  QTimer m_lockConfirmTimer;
  QTimer m_firstReadTimer;          ///< bounds the wait for logind's first answer
};

#endif // MM_FREEDESKTOPSESSIONPROBE_H
