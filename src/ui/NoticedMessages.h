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

#ifndef MM_NOTICEDMESSAGES_H
#define MM_NOTICEDMESSAGES_H

#include "CoreTypes.h"

#include <QList>
#include <QUuid>

/**
 * @class NoticedMessages
 * @brief The messages a notice was given for that are still unread: how many, and the chat of the newest.
 *
 * **Deliberately not the chat list's unread count**: that one also holds
 * the muted chats, a venue's offers and what was left unread before this
 * start, none of which ever called the person. What reminds them that
 * something waits reads this, so it never insists on what was kept quiet
 * at its arrival. Memory only: a restart starts from nothing.
 */
class NoticedMessages
{
public:
  /** @brief A notice was given for message_uuid in chat_id, for how_many messages (more than one after a hold): the newest now. */
  void note( VNumber chat_id, const QUuid& message_uuid, int how_many = 1 );

  /** @brief Core's unread count of a chat: never more of it waits here than that; 0 forgets the chat. True when something changed. */
  bool limitTo( VNumber chat_id, int unread_count );

  /** @brief message_uuid is gone: its chat still waits, no longer at that message. */
  void withdraw( const QUuid& message_uuid );

  void clear() { m_chats.clear(); }

  [[nodiscard]] bool isEmpty() const noexcept { return m_chats.isEmpty(); }
  [[nodiscard]] int count() const noexcept;
  /** @brief The chat of the newest one, or ID_INVALID. */
  [[nodiscard]] VNumber newestChatId() const noexcept;
  /** @brief The newest message of newestChatId(), null when unknown. */
  [[nodiscard]] QUuid newestMessageUuid() const;

private:
  /** @brief One chat's. A plain data holder. */
  struct Waiting
  {
    VNumber chatId{ ID_INVALID };
    QUuid newestUuid;
    int count{ 0 };
  };

  QList<Waiting> m_chats; // by their newest notice, the latest last: a handful
};

#endif // MM_NOTICEDMESSAGES_H
