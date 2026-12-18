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


#ifndef MM_ANDROIDNOTIFIER_H
#define MM_ANDROIDNOTIFIER_H

#include "ChatNotice.h"
#include "DesktopNotifier.h"

#include <QHash>
#include <QList>

class NotificationShadeInterface;

/**
 * @class AndroidNotifier
 * @brief A phone's notifications as WhatsApp and Telegram lay them out on Android: one per chat with its unread lines, a summary from two chats on.
 *
 * NotificationController decides what is notified, as on a desktop; this
 * class only keeps what each chat's notification holds -- its last
 * c_maxLinesPerChat lines, how many arrived -- and tells the shade
 * (NotificationShadeInterface) what to show and take back. **Plain C++,
 * built on every platform**: its decisions are tested on a desktop against
 * a fake shade; only the adapter is Android's.
 *
 * A read chat goes as a whole (withdrawChat()), a message deleted for
 * everyone takes its line (withdraw(): the notification stays while lines
 * are left). The system sounds through the channel (playsItsOwnSound()),
 * so a notice's silent flag is passed on and BeeBEEP never beeps too.
 *
 * **Each chat's notification carries its unread count** (numberFor()), as
 * WhatsApp's and Telegram's do: a launcher's badge sums the notifications'
 * numbers, and one left at 0 counts as 1 -- two chats full of unread
 * messages read 2. A count that changes while the notification shows
 * replaces it silently; the summary carries none, so nothing is counted
 * twice.
 */
class AndroidNotifier : public DesktopNotifier
{
  Q_OBJECT

public:
  /** @brief How many lines a chat's notification keeps: the newest, as Telegram shows. */
  static constexpr int c_maxLinesPerChat = 7;

  explicit AndroidNotifier( NotificationShadeInterface& shade, QObject* parent = nullptr );

  void show( const QString& title, const QString& text, VNumber chat_id, const QUuid& message_uuid ) override;
  [[nodiscard]] bool playsItsOwnSound() const noexcept override { return true; }
  void withdraw( const QUuid& message_uuid ) override;
  void showChatMessage( const ChatNotice& notice ) override;
  void showRing( const QString& title, const QString& text, VNumber chat_id, const QUuid& ring_id ) override;
  void withdrawChat( VNumber chat_id ) override;
  void setChatUnreadCount( VNumber chat_id, int unread_count ) override;
  [[nodiscard]] bool keepsWhatIsUnread() const noexcept override { return true; }

  /** @brief Takes back everything shown: BeeBEEP quits. */
  void withdrawAll();

signals:
  /** @brief "Mark as read" on chat_id's notification: the caller marks it read as opening it would. */
  void markAsReadRequested( VNumber chat_id );

private:
  /** @brief Shows the summary from two chats on, takes it back below: the chat left, which Android cancels with the summary, posted again. */
  void updateSummary();
  /** @brief The number chat_id's notification carries for the launcher's badge: its unread count, never fewer than the messages it stands for. */
  [[nodiscard]] int numberFor( VNumber chat_id ) const;

  NotificationShadeInterface& m_shade;
  QHash<VNumber, QList<ChatNotice>> m_linesByChat; /**< The lines each chat's notification shows, oldest first. */
  QHash<VNumber, int> m_countByChat;               /**< How many messages each chat's notification stands for: more than its lines when they overflowed. */
  QHash<VNumber, int> m_unreadByChat;              /**< Each chat's unread count as last heard, above 0, notified or not. */
  QList<QUuid> m_noticeIds;                        /**< The loose notices shown (a plugin's, a reaction, a ring), so withdraw() tells them from a chat's line. */
  bool m_summaryShown = false;

};

#endif // MM_ANDROIDNOTIFIER_H
