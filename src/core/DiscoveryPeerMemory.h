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


#ifndef MM_DISCOVERYPEERMEMORY_H
#define MM_DISCOVERYPEERMEMORY_H

#include "CircleSight.h"

#include <QByteArray>
#include <QHash>
#include <QList>

#include <functional>

/**
 * @class DiscoveryPeerMemory
 * @brief What the network thread heard first-hand in discovery datagrams, per Announce id.
 *
 * For each id: the last counter accepted, the local interface it was heard
 * on, until when (monotonic) it counts as heard, and what its last Announce
 * declared. It answers the receiver's cheap questions before a signature is
 * verified (a counter not above the last one is a repeat or a replay) and
 * the sender's one question: how many peers are heard on our most crowded
 * interface (N_local, SmartAnnounceSchedule).
 *
 * **Keyed by the id alone**: an id is the public key its Announces verify
 * against, so nobody else can speak under it; whose it is, the network
 * thread never knows (Core learns it on a link).
 *
 * **Bounded**: an id is added only after its signature verified, which
 * costs one of the few verifies a tick allows for an id not known yet
 * (AnnounceConfig::maxNewPeerVerifiesPerTick), and an entry is forgotten at
 * its expiry, at most AnnounceConfig::validityMaxSecs away: at most that
 * cap x that many seconds entries under a sustained flood, about N otherwise.
 * An entry withdrawn by a Bye stops counting at once but keeps its counter
 * until then, so the Announce the Bye followed cannot be replayed.
 */
class DiscoveryPeerMemory
{
public:
  /** @brief What an accepted Announce was, for the id that sent it. */
  enum class Heard
  {
    NewId,    /**< Not in memory: a peer we did not hear, a new id of one we did, or one we forgot. */
    NewStart, /**< Known, and back after its Bye. */
    Renewal   /**< Known, still announced. */
  };

  DiscoveryPeerMemory() = default;

  /** @brief Whether the id is remembered, expired or not yet pruned included. */
  [[nodiscard]] bool isKnown( const QByteArray& id ) const;

  /** @brief Whether counter is not above the last one accepted under the id: a repeat or a replay, dropped before any verify. */
  [[nodiscard]] bool isStale( const QByteArray& id, quint64 counter ) const;

  /**
   * @brief Records a verified Announce.
   * @param id The Announce's id.
   * @param counter Its counter: one not above the last accepted under the id is a repeat or a replay.
   * @param interface_index The interface it arrived on.
   * @param validity_secs The T it declared, clamped here to [min_validity_secs, max_validity_secs] -- our bounds, never the sender's.
   * @param now_msecs Monotonic milliseconds.
   * @param min_validity_secs The lower bound of the clamp (AnnounceConfig).
   * @param max_validity_secs The upper bound of the clamp (AnnounceConfig).
   * @return What it was for that id.
   */
  Heard noteAnnounce( const QByteArray& id, quint64 counter, int interface_index, quint32 validity_secs, qint64 now_msecs, int min_validity_secs,
                      int max_validity_secs );

  /**
   * @brief Records whether the id's Announce just noted was in sight of ours (CircleSight), and what it declared.
   *
   * **An id that comes into sight is owed a dial**: its earlier Announces
   * were heard and dialed nobody, so the next one is a renewal, which
   * alone never asks for a dial -- whichever side's circles changed.
   *
   * @param id The Announce's id.
   * @param circle_tokens Its circle tokens, kept for judgeSightAgain().
   * @param relay Its relay flag, kept too.
   * @param in_sight Whether what it declared puts it in sight of ours.
   * @return True when the id's previous Announce was out of sight (or judgeSightAgain() found it so) and this one is in sight; false for an id not remembered.
   */
  bool noteSight( const QByteArray& id, const QList<QByteArray>& circle_tokens, bool relay, bool in_sight );

  /**
   * @brief Our own circles changed: every id whose last Announce is out of their sight now counts as out of sight.
   *
   * **Never the other way**: an id that comes into sight by our change
   * stays marked out of sight, so that its next Announce -- in sight --
   * is the one that dials it, as when its own circles change. Without
   * this, an id in sight before our change and again in sight at its
   * next Announce (both sides changed in between) would never be dialed.
   * @param local Our new circles and node class.
   * @param circles_count_on Whether circles count on a local interface (CircleNetworkRule): an id last heard where they do not is in sight whatever either side's circles; empty, they count everywhere.
   */
  void judgeSightAgain( const CircleSight::Facts& local, const std::function<bool( int )>& circles_count_on = {} );

  /** @brief Records a verified Bye: the id stops counting as heard, and counter is its last one. False for an id not remembered. */
  bool noteBye( const QByteArray& id, quint64 counter );

  /** @brief N_local: the largest number of live, not withdrawn ids heard on one local interface. */
  [[nodiscard]] int heardPeers( qint64 now_msecs ) const;

  /** @brief Forgets every id whose expiry has passed. */
  void prune( qint64 now_msecs );

  /** @brief Forgets everything -- the network thread stops. */
  void clear() noexcept;

  /** @brief How many ids are remembered, live or not. */
  [[nodiscard]] int size() const noexcept;

private:
  /**
   * @struct Entry
   * @brief One id's memory.
   */
  struct Entry
  {
    quint64 lastCounter{ 0 };
    int interfaceIndex{ 0 };
    qint64 expiresAtMsecs{ 0 };
    bool withdrawn{ false };          /**< A Bye came after the last Announce. */
    bool outOfSight{ false };         /**< The last Announce was out of sight (noteSight()), or our circles changed out of its (judgeSightAgain()). */
    bool relay{ false };              /**< The last Announce's relay flag. */
    QList<QByteArray> circleTokens;   /**< The last Announce's tokens -- 255 of eight bytes at most, ten from this build. */
  };

  QHash<QByteArray, Entry> m_entries; /**< id -> entry; bounded as the class comment says. */
};

#endif // MM_DISCOVERYPEERMEMORY_H
