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


#ifndef MM_SMARTHEARDUNREACHED_H
#define MM_SMARTHEARDUNREACHED_H

#include "CoreTypes.h"

#include <QHash>
#include <QList>
#include <QUuid>

#include <functional>
#include <optional>

/**
 * @class SmartHeardUnreached
 * @brief Decides when a peer heard first-hand but reached by no link and no route is worth one PeerListRequest, and whom to ask.
 *
 * The receiver's half of SmartGossipAudience's rule: a node that hears
 * X's Announce is not sent the gossip event about X by a peer hearing
 * both of them on that interface. When it cannot reach X itself -- a
 * host firewall, `--block-address`, a dial the per-prefix memory
 * refuses -- the route through a third peer is what it must learn, and
 * this class says when to ask for it.
 *
 * **The trigger is a fact, not a timer**: the dialer has ended its
 * attempt toward X's announced address without a handshake
 * (NetworkManager::dialEndedWithoutHandshake(), a refusal before any
 * socket included), and X is still heard with no link and no route --
 * then X is due at the next tick. **The grace is only a backstop** for an
 * attempt whose end is never reported (a dial sitting queued under the
 * budget, one the dialer dropped silently): heard that long with none, X
 * is due anyway. The report arrives only once nothing is held for the
 * address, and an Announce of a new start resets what was reported, so a
 * report never stands for a dial still queued or in flight.
 *
 * **At most once per uuid per announced start** (the counter's high half):
 * a peer heard that nobody reaches would otherwise cost every node one full
 * list per limiter period, for good. A route that appears later through a
 * hop arrives by that hop's own digest.
 *
 * **Decides, never acts**: Core tells it what was heard, what the dialer
 * reported, when a link was lost and what was asked, and asks it which
 * uuids are due and which peer to ask. **Bounded** by the lease table: an
 * entry exists only while its uuid has a live Broadcast claim -- Core
 * forgets it where a claim is dropped (expiry, a void address, a lost
 * interface, a Bye) and where its user row goes.
 *
 * **No per-tick scan of the users**: a uuid found reached is not asked
 * about again (its `reached` mark) until Core reports the reach lost
 * (noteReachLost()), which also restarts the grace -- a peer heard for an
 * hour whose link just dropped gets the redial's time, not a request on
 * the next tick.
 */
class SmartHeardUnreached
{
public:
  /**
   * @struct Target
   * @brief One peer a request could go to, as Core sees it this tick.
   *
   * **Deliberately bare camelCase fields**: a plain data holder, in the
   * style of ConnectionSocketConfig.
   */
  struct Target
  {
    VNumber peerId{ ID_INVALID };
    bool heardOnSameInterface{ false };           /**< Heard first-hand on the interface X is heard on: the peer most likely to reach X. */
    std::optional<qint64> lastListAtMsecs;        /**< When its last full list reached us; empty for never. */
  };

  SmartHeardUnreached() = default;

  SmartHeardUnreached( const SmartHeardUnreached& ) = delete;
  SmartHeardUnreached& operator=( const SmartHeardUnreached& ) = delete;
  SmartHeardUnreached( SmartHeardUnreached&& ) = delete;
  SmartHeardUnreached& operator=( SmartHeardUnreached&& ) = delete;

  /**
   * @brief An Announce of uuid was accepted: the first of a start (re)opens its entry, a renewal changes nothing.
   * @param uuid The announcing node.
   * @param start The announced counter's high half.
   * @param now_msecs Core's monotonic clock.
   */
  void noteHeard( const QUuid& uuid, quint32 start, qint64 now_msecs );

  /** @brief The dialer ended its attempt toward uuid's announced address without a handshake. Ignored for a uuid not heard. */
  void noteDialEnded( const QUuid& uuid );

  /** @brief Our last link to uuid went down: whatever reached it before says nothing now, and the grace starts again for the redial. */
  void noteReachLost( const QUuid& uuid, qint64 now_msecs );

  /** @brief A PeerListRequest went out because of uuid: not due again for this start. */
  void noteAsked( const QUuid& uuid );

  /** @brief Forgets uuid -- it lost its last Broadcast claim, or its user row. */
  void forget( const QUuid& uuid );

  /**
   * @brief The uuids worth a request now, in no particular order; an entry found reached is marked so and not looked at again until noteReachLost().
   * @param now_msecs Core's monotonic clock.
   * @param grace_msecs GossipConfig::unreachedHeardGraceMsecs: the backstop for an attempt whose end is never reported.
   * @param is_unreached Whether uuid has no link and no relay route right now -- Core's fact, asked only of an entry that could be due.
   */
  [[nodiscard]] QList<QUuid> due( qint64 now_msecs, qint64 grace_msecs, const std::function<bool( const QUuid& )>& is_unreached );

  /**
   * @brief Picks the one peer to ask: heard on X's interface first, then the one whose last list is the oldest.
   * @param targets The peers a request may go to now (Core has already left out any it may not ask yet).
   * @return ID_INVALID when targets is empty.
   */
  [[nodiscard]] static VNumber pickTarget( const QList<Target>& targets );

  /** @brief How many uuids are tracked -- exposed for the bound's own test. */
  [[nodiscard]] inline int size() const noexcept;

private:
  /**
   * @struct Entry
   * @brief One heard uuid, for its current announced start.
   */
  struct Entry
  {
    quint32 start{ 0 };
    qint64 heardAtMsecs{ 0 };  /**< The grace's origin: the start's first Announce, or the last reach lost. */
    bool dialEnded{ false };
    bool asked{ false };
    bool reached{ false };
  };

  QHash<QUuid, Entry> m_entries; /**< Bounded as the class comment says. */
};

inline int SmartHeardUnreached::size() const noexcept { return static_cast<int>( m_entries.size() ); }

#endif // MM_SMARTHEARDUNREACHED_H
