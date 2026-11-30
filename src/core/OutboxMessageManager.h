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

#ifndef MM_OUTBOXMESSAGEMANAGER_H
#define MM_OUTBOXMESSAGEMANAGER_H

#include "OutboxEntry.h"

#include <QHash>
#include <QList>

#include <functional>

/**
 * @class OutboxMessageManager
 * @brief Holds messages destined for a peer who isn't confirmed reachable yet, keyed by recipient.
 *
 * The outbound counterpart to a future InboxMessageManager (which will
 * handle *incoming* messages: persist-then-acknowledge) -- deliberately
 * named and built as a separate class rather than reusing one
 * "MessageManager" for both directions, since the two have nothing in
 * common beyond both dealing with Message: this one is a pending-send
 * queue, that one will be a durability/acknowledgment pipeline.
 *
 * Mirrors the legacy codebase's own MessageManager (a QList<MessageRecord>
 * queue, drained by Core::onTickEvent() a few users at a time whenever
 * they reconnect): messages queued here are meant to be drained the same
 * way, by Core, once a recipient is confirmed online -- this class itself
 * has no notion of connectivity or timing, only "what is still waiting for
 * whom".
 */
class OutboxMessageManager
{
public:
  OutboxMessageManager() = default;

  // Disable copy and assignment
  OutboxMessageManager( const OutboxMessageManager& ) = delete;
  OutboxMessageManager& operator=( const OutboxMessageManager& ) = delete;
  OutboxMessageManager( OutboxMessageManager&& ) = delete;
  OutboxMessageManager& operator=( OutboxMessageManager&& ) = delete;

  /**
   * @brief Queues a message for a recipient, appended after anything already queued for them.
   * @param user_id The intended recipient's local VNumber.
   * @param message The message to send once user_id is reachable.
   * @param send_class_hint The sender's in-process class wish, kept with the message until it leaves (OutboxEntry).
   */
  void enqueue( VNumber user_id, const Message& message, std::optional<SmartSendClass::Class> send_class_hint = std::nullopt );

  /**
   * @brief Removes and returns every entry currently queued for a recipient, oldest first.
   * @param user_id The recipient to drain.
   * @return The entries that were queued; empty if none were.
   */
  [[nodiscard]] QList<OutboxEntry> takeEntriesFor( VNumber user_id );

  /**
   * @brief Puts entries back at the front of a recipient's queue, e.g. after a failed send attempt.
   * @param user_id The recipient whose queue to restore.
   * @param entries Entries to reinsert, in their original order, each with its own hint.
   */
  void requeueFront( VNumber user_id, const QList<OutboxEntry>& entries );

  /**
   * @brief Removes every message queued for a recipient that predicate accepts, keeping the others in their order.
   * @param user_id The recipient whose queue to filter.
   * @param predicate True for a message to remove.
   * @return How many were removed.
   */
  int removeIf( VNumber user_id, const std::function<bool( const Message& )>& predicate );

  /**
   * @brief Puts entry in the place of the first message queued for a recipient that predicate accepts.
   * @param user_id The recipient whose queue to look in.
   * @param entry The entry that takes that place, its hint included.
   * @param predicate True for the message to replace.
   * @return False, and nothing changed, when no queued message was accepted.
   */
  bool replaceFirst( VNumber user_id, const OutboxEntry& entry, const std::function<bool( const Message& )>& predicate );

  /** @brief Returns how many messages are currently queued for a recipient. */
  [[nodiscard]] int countFor( VNumber user_id ) const;

  /** @brief Returns true if no recipient has anything queued. */
  [[nodiscard]] bool isEmpty() const noexcept;

  /** @brief Returns every recipient with at least one message currently queued, the longest-waiting first. */
  [[nodiscard]] QList<VNumber> usersWithPendingMessages() const;

private:
  QHash<VNumber, QList<OutboxEntry>> m_pending;

  /**
   * The recipients of m_pending, in the order their queues were started.
   *
   * **Because the tick serves only a few of them per pass**
   * (OutboxConfig::maxUsersDrainedPerTick), the order is what decides who
   * waits -- and m_pending.keys() answered with whatever this process's
   * QHash seed produced, so a recipient could be skipped pass after pass
   * for no reason at all, and a test could pass in one build and fail in
   * another. A QList and not a QQueue: requeueFront() has to put a
   * recipient back at the *front*, since its messages were taken and
   * could not be delivered, and it is owed its turn.
   */
  QList<VNumber> m_waitingOrder;
};

#endif // MM_OUTBOXMESSAGEMANAGER_H
