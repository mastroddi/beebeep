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


#ifndef MM_COMPACTOUTBOX_H
#define MM_COMPACTOUTBOX_H

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QUuid>

#include <optional>

/**
 * @class CompactOutbox
 * @brief The compact messages sent to a contact and not yet acknowledged, resent each time the contact is heard again.
 *
 * Over a mesh nobody knows a route: a message goes out when the contact's
 * presence is heard, and again at the next presence until their ack
 * arrives. An entry holds the content, not the packet -- the caller seals
 * it afresh at every attempt, so a resend has new bytes and passes the
 * relays' seen-sets -- and is given up after 8 attempts or 24 hours
 * (setLimits() changes both), the sender's outbox of a store-and-forward
 * mesh.
 *
 * **Deliberately no timer of its own**: an attempt is due only when the
 * contact is heard (due()), a lost ack costs one more attempt at the next
 * presence, and a contact never heard leaves the message waiting -- the air
 * is shared, nothing is flooded blind.
 *
 * **Pure**: the caller passes the clock; nothing runs on its own.
 */
class CompactOutbox
{
public:
  /** @brief One message waiting for its ack. */
  struct Entry
  {
    QUuid user;
    quint32 messageId{ 0 };
    quint8 contentKind{ 0 };
    QByteArray content;
    qint64 queuedMsecs{ 0 };
    int attempts{ 0 };
  };

  /** @brief What a contact heard again asks of the caller. */
  struct Due
  {
    QList<Entry> send;    // to seal and send now, each counted as an attempt
    QList<Entry> givenUp; // out of attempts or too old: never acknowledged
  };

  CompactOutbox() = default;

  /**
   * @brief Changes how long a message waits and how many times it is sent, for every message from the next call on.
   * @param hold_msecs From when a message was queued; at least 1.
   * @param max_attempts At least 1.
   */
  void setLimits( qint64 hold_msecs, int max_attempts ) noexcept;

  /** @brief Queues a message; the same (user, message id) twice keeps the first. */
  void add( const QUuid& user, quint32 message_id, quint8 content_kind, const QByteArray& content, qint64 now_msecs );

  /** @brief The contact was heard: every message waiting for them is due, unless it is given up. */
  [[nodiscard]] Due due( const QUuid& user, qint64 now_msecs );

  /**
   * @brief One message is due alone, as due() would make it: a new message sent at once, the others left for the contact's next hearing.
   * @return The entry, counted as an attempt; none when it is not waiting, or is given up here (it leaves).
   */
  [[nodiscard]] std::optional<Entry> attempt( const QUuid& user, quint32 message_id, qint64 now_msecs );

  /** @brief The contact acknowledged these ids: their entries leave. @return The ids that were waiting. */
  [[nodiscard]] QList<quint32> acknowledge( const QUuid& user, const QList<quint32>& message_ids );

  /** @brief Drops the entries queued the hold or more before now_msecs. @return Them, given up. */
  [[nodiscard]] QList<Entry> expire( qint64 now_msecs );

  /** @brief Drops every entry for user: the contact was removed. */
  void removeUser( const QUuid& user );

  /** @brief How many messages wait for user. */
  [[nodiscard]] qsizetype pendingFor( const QUuid& user ) const;

  /** @brief The ids of the messages waiting for user, in the order queued. */
  [[nodiscard]] QList<quint32> messageIdsFor( const QUuid& user ) const;

  /** @brief How many messages wait in all. */
  [[nodiscard]] qsizetype size() const noexcept;

private:
  qint64 m_holdMsecs{ 24 * 60 * 60 * 1000 };
  int m_maxAttempts{ 8 };
  QHash<QUuid, QList<Entry>> m_entries; // per contact, in the order queued
};

#endif // MM_COMPACTOUTBOX_H
