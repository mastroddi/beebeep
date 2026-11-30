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

#ifndef MM_GOSSIPHINTTABLE_H
#define MM_GOSSIPHINTTABLE_H

#include "CoreTypes.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QUuid>

/**
 * @class GossipHintTable
 * @brief The people a neighbour's gossip named and this node holds no user row for: each one's first reported key and the reporter it is charged to.
 *
 * A uuid in a gossip entry is one neighbour's word and costs that neighbour
 * nothing to make up, so it earns no row and nothing written to disk. It is
 * remembered here, in memory, until something proves it: its own identity
 * card, an envelope it sealed, a direct link.
 *
 * **The first key reported stands**: a hint has nobody to ask, and the
 * first report is what a row would have pinned. A later different one is
 * only counted, by the caller.
 *
 * **Two charges, deliberately apart.** The cap's (chargedTo()): whichever
 * reporter named it first -- until a key comes, then the one that reported
 * the key; the hint's life is its routes, not that reporter's link, so
 * RelayRoutingTable, which holds both, moves it when the reporter goes and
 * a route remains. The key's (keyReportedBy()): who reported the key held,
 * and it **never moves** -- a row the key opens is made by whoever chose
 * the key, never by a hop that only named the uuid. When that reporter is
 * gone for good (its row swept), disownKey() leaves the key standing with
 * nobody to pay for it; only the **same** key, reported again, is adopted
 * by its new reporter -- a different one still only disagrees, so the path
 * is no weaker than the first report. A person whose key really changed
 * stays unreachable through the hint until it goes with its routes, as it
 * did before.
 *
 * **The reporter holding the most loses first, its oldest first**
 * (evictOver()). **Rejected**: plainly the oldest overall -- one neighbour
 * sending full lists of fresh uuids would then flush every honest
 * neighbour's hints.
 */
class GossipHintTable
{
public:
  /** @brief What a report did to the hint's key. */
  enum class KeyReport
  {
    None,        /**< The report carried no key, or the same one. */
    Stored,      /**< The first key this hint has. */
    Disagrees    /**< Another key than the one held: the held one stands. */
  };

  GossipHintTable();

  GossipHintTable( const GossipHintTable& ) = delete;
  GossipHintTable& operator=( const GossipHintTable& ) = delete;
  GossipHintTable( GossipHintTable&& ) = delete;
  GossipHintTable& operator=( GossipHintTable&& ) = delete;

  /**
   * @brief Records that reporter_id named uuid, reporting e2e_key (empty for none); a new hint, or the first key of a known one, is charged to it, a known one counts as announced now.
   *
   * The same key as the one held, while nobody owns it (disownKey()), is adopted: reporter_id becomes its reporter
   * and takes the charge, and the report is Stored.
   * @return What the report did to the hint's key.
   */
  KeyReport note( const QUuid& uuid, VNumber reporter_id, const QByteArray& e2e_key );

  [[nodiscard]] bool contains( const QUuid& uuid ) const;

  /** @brief The key held for uuid; empty if none, or no such hint. */
  [[nodiscard]] QByteArray key( const QUuid& uuid ) const;

  /** @brief The reporter uuid is charged to; ID_INVALID if no such hint. */
  [[nodiscard]] VNumber chargedTo( const QUuid& uuid ) const;

  /** @brief Moves uuid's charge to reporter_id; no-op if no such hint. */
  void chargeTo( const QUuid& uuid, VNumber reporter_id );

  /** @brief The reporter of the key held for uuid, who pays for a row it opens; ID_INVALID with no key, no reporter, or no such hint. */
  [[nodiscard]] VNumber keyReportedBy( const QUuid& uuid ) const;

  /** @brief Clears who reported uuid's key, the key kept; no-op if no such hint. */
  void disownKey( const QUuid& uuid );

  /** @brief Forgets uuid; no-op if no such hint. */
  void forget( const QUuid& uuid );

  [[nodiscard]] int size() const noexcept;

  /**
   * @brief Forgets hints until max_hints remain, from the reporter holding the most, its oldest announcement first.
   * @return The uuids forgotten; empty if the table was within max_hints.
   */
  [[nodiscard]] QList<QUuid> evictOver( int max_hints );

private:
  struct Hint
  {
    VNumber reporterId = ID_INVALID;    /**< The cap's charge: moves with the routes (chargeTo()). */
    VNumber keyReporterId = ID_INVALID; /**< Who reported e2eKey: pays for what it opens, never moved; cleared by disownKey(). */
    QByteArray e2eKey;
    quint64 announcedOrder = 0;
  };

  QHash<QUuid, Hint> m_hints;
  quint64 m_order = 0;
};

#endif // MM_GOSSIPHINTTABLE_H
