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

#ifndef MM_INBOXMESSAGEMANAGER_H
#define MM_INBOXMESSAGEMANAGER_H

#include "ChatMessage.h"

#include <QHash>
#include <QUuid>

/**
 * @class InboxMessageManager
 * @brief Tracks an incoming ChatMessage from the moment it's decoded until its persistence is confirmed, so its DeliveryAck is never sent early.
 *
 * The inbound counterpart to OutboxMessageManager, implementing the
 * "persist-then-acknowledge" rule: a DeliveryAck sent the instant a message
 * is decoded would come with no guarantee its (asynchronous, cross-thread)
 * database save had even started yet, let alone finished. A crash or power
 * loss on this machine between "ack sent" and "row actually committed"
 * would leave the sender believing the message survived here when it never
 * did.
 *
 * Deliberately a plain, synchronous data structure like OutboxMessageManager
 * -- no QObject, no threading, no database access of its own. Core owns one
 * instance and is the only thing that touches it: trackPending() when a
 * message is decoded (before any ack is sent), take() once ServiceHost
 * reports the database round-trip's outcome back to Core
 * (Core::onChatMessageSaved()). No separate sender-id field is kept
 * here -- the tracked ChatMessage already carries its own senderId(), set
 * by onChatMessageReceived() before tracking, so take()'s result alone is
 * enough to both re-emit chatMessageAdded() and address the DeliveryAck.
 */
class InboxMessageManager
{
public:
  InboxMessageManager() = default;

  // Disable copy and assignment
  InboxMessageManager( const InboxMessageManager& ) = delete;
  InboxMessageManager& operator=( const InboxMessageManager& ) = delete;
  InboxMessageManager( InboxMessageManager&& ) = delete;
  InboxMessageManager& operator=( InboxMessageManager&& ) = delete;

  /**
   * @brief Registers an incoming ChatMessage as awaiting persistence confirmation, keyed by its own messageUuid().
   * @param message The decoded ChatMessage, not yet acknowledged.
   */
  void trackPending( const ChatMessage& message );

  /**
   * @brief Removes and returns the tracked entry for message_uuid, if any.
   * @param message_uuid The uuid a persistence-completion callback reported.
   * @return The tracked ChatMessage; a default-constructed (isValid() == false) one if not (or no longer) tracked.
   */
  [[nodiscard]] ChatMessage take( const QUuid& message_uuid );

  /** @brief Whether message_uuid is awaiting persistence confirmation right now: a sender's retry of it is not a new message. */
  [[nodiscard]] bool contains( const QUuid& message_uuid ) const;

  /** @brief The entry tracked for message_uuid, left tracked; a default-constructed (isValid() == false) one if none. */
  [[nodiscard]] ChatMessage pending( const QUuid& message_uuid ) const;

  /** @brief Returns true if no message is currently awaiting persistence confirmation. */
  [[nodiscard]] bool isEmpty() const noexcept;

private:
  QHash<QUuid, ChatMessage> m_pending;
};

#endif // MM_INBOXMESSAGEMANAGER_H
