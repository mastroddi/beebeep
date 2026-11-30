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


#ifndef MM_NOTIFICATIONSHADEINTERFACE_H
#define MM_NOTIFICATIONSHADEINTERFACE_H

#include "ChatNotice.h"
#include "CoreTypes.h"

#include <QList>
#include <QObject>
#include <QString>
#include <QUuid>

/**
 * @class NotificationShadeInterface
 * @brief A phone's notification shade as AndroidNotifier sees it: one notification per chat, a summary, a few loose notices.
 *
 * The seam between AndroidNotifier's bookkeeping (which lines a chat's
 * notification holds, when the summary shows, what a read or a delete
 * takes back) and the system that draws them. The adapter is
 * AndroidNotificationShade (Java's NotificationManager); a test uses a
 * fake that records what the shade would show. Every word arrives
 * already translated.
 */
class NotificationShadeInterface : public QObject
{
  Q_OBJECT

public:
  explicit NotificationShadeInterface( QObject* parent = nullptr ) : QObject( parent ) {}
  ~NotificationShadeInterface() override = default;

  /**
   * @brief Shows, or replaces, chat_id's one notification with lines, oldest first; the newest gives its title, group and time.
   * @param chat_id The chat whose notification this is; a second post for it replaces the first.
   * @param lines The unread lines, oldest first.
   * @param number How many unread messages it stands for: a launcher's badge sums them.
   * @param silent True: replaced without a sound or a heads-up of its own.
   */
  virtual void postChat( VNumber chat_id, const QList<ChatNotice>& lines, int number, bool silent ) = 0;
  /** @brief Takes back chat_id's notification. */
  virtual void cancelChat( VNumber chat_id ) = 0;
  /** @brief Shows, or replaces, the summary that bundles the chats' notifications: never a sound of its own. */
  virtual void postSummary( const QString& text ) = 0;
  /** @brief Takes back the summary, and with it every chat's notification grouped under it (Android's own rule). */
  virtual void cancelSummary() = 0;
  /**
   * @brief Shows a notification that is not a chat's: a plugin's notice, a reaction, a ring.
   * @param notice_id Names the notice for cancelNotice().
   * @param title Already translated.
   * @param text Already translated.
   * @param chat_id The chat a tap opens; ID_INVALID for none.
   * @param is_ring True: on the calls' channel, always silent (BeeBEEP's ring sounds).
   */
  virtual void postNotice( const QUuid& notice_id, const QString& title, const QString& text, VNumber chat_id, bool is_ring ) = 0;
  /** @brief Takes back the notice notice_id. */
  virtual void cancelNotice( const QUuid& notice_id ) = 0;
  /** @brief Takes back everything BeeBEEP shows: BeeBEEP quits. */
  virtual void cancelAll() = 0;

signals:
  /** @brief A chat's notification, or a notice, was tapped: open chat_id at message_uuid (ID_INVALID for a notice of no chat). */
  void tapped( VNumber chat_id, const QUuid& message_uuid );
  /** @brief A chat's "Mark as read" was tapped. */
  void markAsReadTapped( VNumber chat_id );

};

#endif // MM_NOTIFICATIONSHADEINTERFACE_H
