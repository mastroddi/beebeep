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


#ifndef MM_CIRCLESHEARD_H
#define MM_CIRCLESHEARD_H

#include "CircleSight.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QUuid>

#include <optional>

/**
 * @class CirclesHeard
 * @brief What the people heard on this network last announced of their circles -- as tokens -- per uuid, for as long as a lease would last.
 *
 * Fed by every Announce of an id a link bound (AnnounceBindingTable), **in
 * sight or not**: it answers what no lease can, since an installation out
 * of sight holds none -- **whether its last Announce is in sight of ours**
 * (inSight()), so that a dial asked for by something other than its
 * Announce -- a gossip entry, a saved address, a queue -- is not made
 * toward an installation we already know to be out of sight, and a link
 * just up is judged at once.
 *
 * **Tokens, never names**: an Announce carries a CircleToken per circle,
 * salted by its id; what it says is judged against our own circles each
 * time it is asked, so a change of ours needs nothing noted again.
 *
 * **Bounded as the lease is, with no number of its own**: an entry exists
 * only for a bound id -- a peer linked now or a claim ago -- and expires with
 * the claim that Announce would earn
 * (ReachabilityLeaseTable::broadcastExpiryMsecs()), on Core's tick; each
 * entry holds at most ten 8-byte tokens.
 */
class CirclesHeard
{
public:
  /**
   * @struct Heard
   * @brief One uuid's last Announce, as far as sight goes.
   */
  struct Heard
  {
    QByteArray id;                  /**< The Announce's id: its tokens' salt. */
    QList<QByteArray> circleTokens; /**< One per circle it announced. */
    bool relay{ false };            /**< Its relay flag. */
    qint64 notedAt{ 0 };            /**< When it was heard: the caller's arrival number. */

    /** @brief Whether it is in sight of local (CircleSight on its tokens). */
    [[nodiscard]] bool isInSightOf( const CircleSight::Facts& local ) const;
  };

  /**
   * @struct Expired
   * @brief One declaration expire() forgot.
   */
  struct Expired
  {
    QUuid uuid;
    Heard heard; /**< What uuid had announced. */
  };

  CirclesHeard() = default;

  /**
   * @brief Records what uuid's Announce just declared, replacing what it declared before.
   * @param uuid Whose the Announce's id is.
   * @param heard Its id, tokens, relay flag and arrival number.
   * @param expires_at_msecs Monotonic milliseconds when this is forgotten unless a newer Announce renews it.
   */
  void note( const QUuid& uuid, const Heard& heard, qint64 expires_at_msecs );

  /** @brief What uuid last announced, if remembered. */
  [[nodiscard]] std::optional<Heard> heardOf( const QUuid& uuid ) const;

  /** @brief Every uuid whose declaration is remembered, in no particular order -- what is judged again when our own circles change. */
  [[nodiscard]] QList<QUuid> uuids() const;

  /**
   * @brief Forgets every entry whose expiry has passed -- on Core's tick, no timer per entry.
   * @return The entries forgotten, in no particular order: what each uuid had announced.
   */
  QList<Expired> expire( qint64 now_msecs );

  /** @brief Forgets uuid -- its Bye was accepted, or circles stopped counting. */
  void forget( const QUuid& uuid );

  /** @brief How many uuids are remembered. */
  [[nodiscard]] inline int size() const noexcept { return static_cast<int>( m_entries.size() ); }

private:
  /**
   * @struct Entry
   * @brief One uuid's last declaration.
   */
  struct Entry
  {
    Heard heard;
    qint64 expiresAtMsecs{ 0 };
  };

  QHash<QUuid, Entry> m_entries; /**< Bounded as the class comment says. */
};

#endif // MM_CIRCLESHEARD_H
