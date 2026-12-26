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

#ifndef MM_FREEDESKTOPNOTIFIER_H
#define MM_FREEDESKTOPNOTIFIER_H

#include "DesktopNotifier.h"

#include <QDBusConnection>
#include <QGuiApplication>
#include <QHash>
#include <QStringList>
#include <QPair>
#include <QVariantMap>

/**
 * @class FreedesktopNotifier
 * @brief Linux desktop notifications through `org.freedesktop.Notifications` on the session bus.
 *
 * The DesktopNotifier NotificationController uses on a Linux desktop. Each
 * show() is a `Notify()` call; the id the daemon answers is kept with its
 * chat and message, so **a click reaches the notification's own chat**
 * (`ActionInvoked` names the id) -- the "last shown wins" limit of
 * QSystemTrayIcon::messageClicked() is gone. `NotificationClosed` forgets
 * the id. The notification carries a "default" action (a click on it),
 * the `desktop-entry` hint "beebeep", the `im.received` category, the icon
 * FreedesktopNotificationIcon names (the theme's or the cached logo), and the
 * `suppress-sound` hint: the sound is BeeBEEP's own (NotificationSound),
 * never the desktop's as well.
 *
 * **The tray stays the fallback**: when the bus is not connected, or the
 * call fails (no daemon answers), that notification goes to the fallback
 * DesktopNotifier -- SystemTrayController's showMessage() -- and its
 * clicked() is relayed as this one's, so nothing upstream needs to know
 * which one showed it. **Without markup** (TrayText): the tray may hand
 * its message, as it is, to the very daemon that refused it.
 *
 * **On Wayland a click brings its own permission** (`ActivationToken`,
 * sent just before `ActionInvoked`): without it GNOME refuses the focus to
 * a program in the background and says only "BeeBEEP is ready". It is put
 * where Qt looks for it, `XDG_ACTIVATION_TOKEN`, as Qt's own tray does: the
 * first window that asks for the focus, the main one or a chat's own,
 * spends it.
 */
class FreedesktopNotifier : public DesktopNotifier
{
  Q_OBJECT

public:
  /**
   * @brief Listens for the daemon's ActionInvoked and NotificationClosed on bus.
   * @param bus The session bus (a test hands its own).
   * @param p_fallback Shows what the daemon cannot, e.g. SystemTrayController; may be null (then silent). Must outlive this object.
   * @param platform_name Qt's platform: a click's token is handed on only on Wayland, where Qt reads it.
   * @param parent Optional QObject parent.
   */
  FreedesktopNotifier( const QDBusConnection& bus, DesktopNotifier* p_fallback, const QString& platform_name = QGuiApplication::platformName(), QObject* parent = nullptr );

  /** @brief Asks the daemon to show it; a failure hands it to the fallback. */
  void show( const QString& title, const QString& text, VNumber chat_id, const QUuid& message_uuid ) override;

  /** @brief False: every notification carries the `suppress-sound` hint, and the tray fallback is silent on Linux. */
  [[nodiscard]] bool playsItsOwnSound() const noexcept override;

  /** @brief True while the daemon's GetCapabilities() lists `sound`: asked at start and again whenever the daemon's name changes owner. */
  [[nodiscard]] bool canPlaySystemSound() const noexcept override;

  /** @brief Asks the daemon to close every notification still shown for message_uuid (`CloseNotification()`). */
  void withdraw( const QUuid& message_uuid ) override;

  /**
   * @brief The hints a Notify() carries: the desktop entry, the category, and the request for silence -- or, with
   *        system_sound, the theme's `message-new-instant` sound instead.
   */
  [[nodiscard]] static QVariantMap notificationHints( bool system_sound = false );

  /**
   * @brief text as the body Notify() is given: '&', '<' and '>' escaped when the daemon reads markup, as it is otherwise.
   *
   * A body is a peer's words -- a name, a message's preview -- and a daemon
   * listing `body-markup` renders `<b>`, `<a href>` and `<img src>` in it.
   * Only the three entities the specification promises: a daemon that reads
   * markup knows them, one that does not shows the text as it is.
   */
  [[nodiscard]] static QString shownBody( const QString& text, bool daemon_reads_markup );

  /** @brief How many shown notifications still wait for a click or a close -- for the tests. */
  [[nodiscard]] int pendingCount() const noexcept;

private slots:
  /**
   * @brief The daemon answered Notify(): keeps notification_id's target.
   *
   * A slot, not only a lambda, so the tests can play the daemon's side.
   */
  void onNotified( uint notification_id, VNumber chat_id, const QUuid& message_uuid );

  /** @brief No daemon answered: the fallback shows it. */
  void onNotifyFailed( const QString& title, const QString& text, VNumber chat_id, const QUuid& message_uuid );

  /** @brief The daemon reports a click (the "default" action, or any other) on notification_id. */
  void onActionInvoked( uint notification_id, const QString& action_key );

  /** @brief The daemon gives, just before a click on notification_id, the desktop's permission to come forward: kept for that click. */
  void onActivationToken( uint notification_id, const QString& token );

  /** @brief The daemon closed notification_id (expired, dismissed, replaced): forgotten. */
  void onNotificationClosed( uint notification_id, uint reason );

  /** @brief The daemon's GetCapabilities() answer: whether it reads markup in a body (`body-markup`), whether it sounds (`sound`). */
  void onCapabilities( const QStringList& capabilities );

  /** @brief Asks the daemon now on the bus for its capabilities (none there: it cannot sound). */
  void askCapabilities();

private:
  /**
   * @brief Puts token where the next request for the focus spends it, and takes it back when nobody has.
   *
   * **Never left there**: a token too old would be spent, and refused, in
   * place of the fresh one a later request asks for, and every program
   * BeeBEEP starts would inherit it.
   */
  void handOver( const QString& token );

  QDBusConnection m_bus;
  DesktopNotifier* mp_fallback;
  QString m_appIcon{ QStringLiteral( "beebeep" ) }; /**< FreedesktopNotificationIcon::apply()'s, decided at construction. */
  QVariantMap m_iconHints;                          /**< ...and its image-path hint, when it names the cached logo. */
  QHash<uint, QPair<VNumber, QUuid>> m_targets;
  QHash<uint, QString> m_activationTokens; /**< Of a notification of ours, between its token and its click. */
  bool m_takesActivationTokens;            /**< On Wayland. */
  bool m_daemonReadsMarkup{ true }; /**< Until GetCapabilities() answers, as if it did: an escaped body is the safe guess. */
  bool m_daemonSounds{ false };     /**< GetCapabilities() lists `sound`: until it answers, not. */
};

#endif // MM_FREEDESKTOPNOTIFIER_H
