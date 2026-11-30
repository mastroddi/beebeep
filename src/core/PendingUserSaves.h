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

#ifndef MM_PENDINGUSERSAVES_H
#define MM_PENDINGUSERSAVES_H

#include "User.h"

#include <QHash>
#include <QMutex>

#include <optional>

/**
 * @class PendingUserSaves
 * @brief The users whose row waits for a save on the database thread, each with the latest state Core has given for it.
 *
 * ServiceHost queues one database task per user, not one per
 * Core::userUpdated: while a user's task waits in the database thread's
 * queue, a newer userUpdated only replaces the snapshot here, and the
 * task writes whatever is here when it runs -- always the latest state,
 * never the one of when it was queued. A peer's identity alone is up to
 * three updates in one call (the profile, the pinned signing key, the
 * identity card), and a newcomer to a mesh of 100 meets a hundred peers
 * at once: one save each instead of three, and a chat message's own save
 * does not wait behind the rest.
 *
 * **The crossing between two threads**: offer() and drop() run on the
 * main thread, where the User value is copied from UserManager; take()
 * runs on the database thread, which never reads UserManager. One mutex,
 * held only to move a value in or out.
 *
 * **A ticket per queued task**, so that a user removed and added again
 * while its first task still waits is saved by the second task only: the
 * first finds a ticket that is not its own and writes nothing, and the
 * removal queued between the two runs in between (drop()).
 *
 * **Bounded** by the users with a task in the queue: an entry leaves when
 * its task takes it, or when drop() removes it; ServiceHost starts a fresh
 * one with every database thread, so a task lost with a stopped thread
 * never pins an entry.
 *
 * **Deliberately not a priority lane** for chat messages: a message that
 * overtook its sender's own first save would break the ordering the
 * schema relies on. The saves are fewer, their order unchanged.
 */
class PendingUserSaves
{
public:
  PendingUserSaves() = default;
  PendingUserSaves( const PendingUserSaves& ) = delete;
  PendingUserSaves& operator=( const PendingUserSaves& ) = delete;
  PendingUserSaves( PendingUserSaves&& ) = delete;
  PendingUserSaves& operator=( PendingUserSaves&& ) = delete;

  /**
   * @brief Records user's latest state; says whether a task must be queued for it.
   * @return The ticket of the new task to queue, or 0 when a task already waiting will write this state.
   */
  [[nodiscard]] quint64 offer( const User& user );

  /**
   * @brief Removes and returns the state the task holding ticket must write.
   * @return Nothing when the user was dropped, or re-offered under another task's ticket, since that task was queued.
   */
  [[nodiscard]] std::optional<User> take( VNumber user_id, quint64 ticket );

  /** @brief Forgets user_id's pending state: the user is gone, and its waiting task must write nothing back. */
  void drop( VNumber user_id );

  /** @brief How many users have a task waiting. */
  [[nodiscard]] int size() const;

private:
  struct Pending
  {
    User user;
    quint64 ticket = 0;
  };

  mutable QMutex m_mutex;
  QHash<VNumber, Pending> m_pending;
  quint64 m_lastTicket = 0;
};

#endif // MM_PENDINGUSERSAVES_H
