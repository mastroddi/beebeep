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
#include <QString>
#include <QUuid>

#include <optional>

/**
 * @class CirclesHeard
 * @brief What the installations heard on this network last announced of their circles and class, per uuid, for as long as a lease would last.
 *
 * Fed by every Announce Core accepted against the pins, **in sight or
 * not**: it answers two questions no lease can, since an installation out
 * of sight holds none. **What a uuid last declared** (factsOf()), so that
 * a dial asked for by something other than its Announce -- a gossip
 * entry, a saved address, a queue -- is not made toward an installation
 * we already know to be out of sight. **Which circles are on this
 * network** (names()), each with how many installations announce it, to
 * offer when one is added.
 *
 * **Bounded as the lease is, with no number of its own**: an entry is
 * added only for an Announce the network thread verified -- a capped
 * number of new pairs a tick -- and expires with the claim that Announce
 * would earn (ReachabilityLeaseTable::broadcastExpiryMsecs()), on Core's
 * tick; each entry holds at most one wire-bounded CircleList.
 *
 * **Nothing here is trusted beyond withholding a dial or naming a
 * circle, unless it came under the pinned key**: for a uuid with no
 * pinned key, the last Announce under any key is what it declared, as
 * for its claims; once a key is pinned -- a link's handshake proved it --
 * an entry heard under another key declares nothing, so an Announce
 * forged for a uuid never met cannot close that installation's first
 * link. Each entry keeps the E2E key its Announce carried (the signing
 * key's pair, checked before it is noted) to be told apart.
 */
class CirclesHeard
{
public:
  /** @brief One circle named on this network. */
  struct Name
  {
    QString text;   /**< The spelling most of its installations use; of two as common, the first in QString order. */
    int count{ 0 }; /**< How many installations announce it. */
  };

  /** @brief One declaration expire() forgot. */
  struct Expired
  {
    QUuid uuid;
    CircleSight::Facts facts; /**< What uuid had declared. */
    qint64 notedAt{ 0 }; /**< When its Announce was heard: the caller's arrival number. */
    QByteArray e2eKey; /**< The E2E key its Announce carried. */
  };

  CirclesHeard() = default;

  /**
   * @brief Records what uuid's Announce just declared, replacing what it declared before.
   * @param uuid The announcing installation.
   * @param facts Its circles and node class, as declared.
   * @param e2e_key The E2E key its Announce carried: what factsOf() matches against a pinned key.
   * @param expires_at_msecs Monotonic milliseconds when this is forgotten unless a newer Announce renews it.
   * @param noted_at The caller's number for this arrival, growing: what notedAtOf() answers, to tell this from what a link declared later or earlier.
   */
  void note( const QUuid& uuid, const CircleSight::Facts& facts, const QByteArray& e2e_key, qint64 expires_at_msecs, qint64 noted_at );

  /**
   * @brief What uuid last declared, if an Announce of it is remembered under pinned_e2e_key.
   * @param uuid The announcing installation.
   * @param pinned_e2e_key The E2E key pinned for uuid; empty when none is, and then an Announce under any key counts.
   */
  [[nodiscard]] std::optional<CircleSight::Facts> factsOf( const QUuid& uuid, const QByteArray& pinned_e2e_key ) const;

  /** @brief When uuid's remembered declaration was heard, as note()'s noted_at; none when factsOf() with the same key answers none. */
  [[nodiscard]] std::optional<qint64> notedAtOf( const QUuid& uuid, const QByteArray& pinned_e2e_key ) const;

  /** @brief Every uuid whose declaration is remembered, in no particular order -- what is judged again when our own circles change. */
  [[nodiscard]] QList<QUuid> uuids() const;

  /** @brief Every circle announced on this network, the most announced first, then by spelling. */
  [[nodiscard]] QList<Name> names() const;

  /**
   * @brief Forgets every entry whose expiry has passed -- on Core's tick, no timer per entry.
   * @return The entries forgotten, in no particular order: what each uuid had declared.
   */
  QList<Expired> expire( qint64 now_msecs );

  /** @brief Forgets uuid -- its Bye was accepted. */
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
    CircleSight::Facts facts;
    QByteArray e2eKey;
    qint64 expiresAtMsecs{ 0 };
    qint64 notedAt{ 0 };
  };

  /** @brief The entry of uuid, if one is remembered under pinned_e2e_key (any key when it is empty). */
  [[nodiscard]] const Entry* entryUnder( const QUuid& uuid, const QByteArray& pinned_e2e_key ) const;

  QHash<QUuid, Entry> m_entries; /**< Bounded as the class comment says. */
};

#endif // MM_CIRCLESHEARD_H
