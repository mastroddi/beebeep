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

#ifndef MM_DESKTOPNOTIFIER_H
#define MM_DESKTOPNOTIFIER_H

#include "ChatNotice.h"
#include "CoreTypes.h"

#include <QObject>
#include <QString>
#include <QUuid>

/**
 * @class DesktopNotifier
 * @brief One small seam between "a message needs an OS-level notification" and however this platform actually raises one.
 *
 * Same interface-seam shape this project already uses for a Qt class
 * with no virtuals to hook a test double into -- here the seam is for
 * swapping notification backends, not testability. FreedesktopNotifier
 * is the one on a Linux desktop (the session bus), WindowsToastNotifier
 * on Windows (Windows' own toast), SystemTrayController
 * (`QSystemTrayIcon`) the one on macOS and the other two's fallback; a
 * native one for macOS (`UNUserNotificationCenter`) drops in behind this
 * same interface with nothing upstream (`NotificationController`)
 * touched.
 *
 * chat_id/message_uuid are always the click-through target -- "open this
 * chat, scroll to this message" -- never a "kind" discriminator: a chat
 * message and a file offer alike arrive through
 * Core::chatMessageAdded(), which carries exactly this pair.
 */
class DesktopNotifier : public QObject
{
  Q_OBJECT

public:
  explicit DesktopNotifier( QObject* parent = nullptr ) : QObject( parent ) {}
  ~DesktopNotifier() override = default;

  /** @brief Raises an OS-level notification with title/text, remembering chat_id/message_uuid as the target clicked() reports. */
  virtual void show( const QString& title, const QString& text, VNumber chat_id, const QUuid& message_uuid ) = 0;

  /**
   * @brief Whether the system makes a sound of its own for what show() raises.
   *
   * NotificationController plays BeeBEEP's own beep (NotificationSound)
   * only for a notifier that answers false, so a notification never
   * sounds twice.
   */
  [[nodiscard]] virtual bool playsItsOwnSound() const noexcept = 0;

  /**
   * @brief Whether the notifications shown can carry the system's own sound now, in place of BeeBEEP's beep.
   *
   * The person's choice "The system's sound" is offered only where true.
   * **False by default**; a backend that changes its answer (a Linux
   * notification server replaced) emits systemSoundAvailabilityChanged().
   */
  [[nodiscard]] virtual bool canPlaySystemSound() const noexcept { return false; }

  /**
   * @brief Whether the next show() or showChatMessage() carries the system's own sound; NotificationController sets it
   *        around each one, false again after.
   */
  void setSystemSoundForNext( bool with_sound ) noexcept { m_systemSoundForNext = with_sound; }

  /**
   * @brief Whether what show() raises now is handed to a system that will show it to the person.
   *
   * Asked only where a notice must reach the person or be said another way
   * (the window put away: NotificationController::notifyPutAway()).
   * **True by default**: a backend that can read the system's own switch
   * for BeeBEEP, or knows it has only a road the person cannot govern,
   * overrides it.
   */
  [[nodiscard]] virtual bool reachesThePerson() { return true; }

  /**
   * @brief Takes back what show() raised for message_uuid, where the backend can: its sender deleted the message for everyone.
   *
   * **A no-op by default**: a tray balloon or a toast already gone cannot
   * be taken back, and a backend that can overrides this.
   * @param message_uuid The message whose notification goes.
   */
  virtual void withdraw( const QUuid& message_uuid ) { Q_UNUSED( message_uuid ) }

  /**
   * @brief Raises the notification of one chat message.
   *
   * **The default is show() with exactly the notice's title and text**: a
   * desktop backend shows a message as any other notification. A backend
   * that lays a conversation out (Android) overrides it.
   */
  virtual void showChatMessage( const ChatNotice& notice ) { show( notice.title, notice.text, notice.chatId, notice.messageUuid ); }

  /**
   * @brief Raises the notification of a ring (a call): the ringing interface is elsewhere, this one only brings BeeBEEP back to it.
   *
   * **The default is show()**; a backend with a channel for calls (Android) overrides it. Always without a sound of
   * its own: BeeBEEP's ring sounds.
   */
  virtual void showRing( const QString& title, const QString& text, VNumber chat_id, const QUuid& ring_id ) { show( title, text, chat_id, ring_id ); }

  /**
   * @brief Takes back every notification of chat_id, where the backend can: nothing in it is unread any more.
   *
   * **A no-op by default**, as withdraw().
   */
  virtual void withdrawChat( VNumber chat_id ) { Q_UNUSED( chat_id ) }
  /**
   * @brief chat_id has unread_count messages unread now, above 0 (at 0 withdrawChat() follows).
   *
   * **A no-op by default**: only a backend whose notifications carry a
   * count for the launcher's badge keeps it.
   */
  virtual void setChatUnreadCount( VNumber chat_id, int unread_count ) { Q_UNUSED( chat_id ) Q_UNUSED( unread_count ) }

  /**
   * @brief Whether its notifications are where the person finds later what is unread (a phone's shade, its launcher's count).
   *
   * A message BeeBEEP says in its own window is then still given to it, silent.
   * **False by default**: a desktop's notification only interrupts, and would say the same message twice.
   */
  [[nodiscard]] virtual bool keepsWhatIsUnread() const noexcept { return false; }

signals:
  /** @brief The user clicked the notification just shown -- the UI layer responds by opening chat_id at message_uuid. */
  void clicked( VNumber chat_id, const QUuid& message_uuid );

  /** @brief canPlaySystemSound() changed its answer. */
  void systemSoundAvailabilityChanged();

protected:
  /** @brief setSystemSoundForNext()'s value, for show() to read: true only where canPlaySystemSound(). */
  [[nodiscard]] bool systemSoundForNext() const noexcept { return m_systemSoundForNext && canPlaySystemSound(); }

private:
  bool m_systemSoundForNext{ false };

};

#endif // MM_DESKTOPNOTIFIER_H
