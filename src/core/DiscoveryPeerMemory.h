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
#include <QUuid>

#include <functional>

/**
 * @class DiscoveryPeerMemory
 * @brief What the network thread heard first-hand in discovery datagrams, per (uuid, signing key).
 *
 * For each pair: the last counter accepted, the local interface it was
 * heard on, and until when (monotonic) it counts as heard. It answers the
 * receiver's cheap questions before a signature is verified (a counter not
 * above the last one is a repeat or a replay) and the sender's one
 * question: how many peers are heard on our most crowded interface
 * (N_local, SmartAnnounceSchedule).
 *
 * **Keyed by the pair, not by the uuid**: the network thread holds no pins
 * (Core does), so a memory of "the first key heard for X" would let
 * whoever announces X's uuid first, with a huge counter, shadow X's real
 * Announces until it expired. By pair, a forger's counter never touches
 * X's; which key is X's is Core's question (the pin).
 *
 * **Bounded**: a pair is added only after its signature verified, which
 * costs one of the few verifies a tick allows for a pair not known yet
 * (AnnounceConfig::maxNewPeerVerifiesPerTick), and an entry is forgotten at
 * its expiry, at most AnnounceConfig::validityMaxSecs away: at most that
 * cap x that many seconds entries under a sustained flood, about N otherwise.
 * An entry withdrawn by a Bye stops counting at once but keeps its counter
 * until then, so the Announce the Bye followed cannot be replayed.
 */
class DiscoveryPeerMemory
{
public:
  /** @brief What an accepted Announce was, for the pair that sent it. */
  enum class Heard
  {
    NewPair,  /**< Not in memory: a peer we did not hear, or one we forgot. */
    NewStart, /**< Known, and its counter's high half moved (that node started again), or back after its Bye. */
    Renewal   /**< Known, same start. */
  };

  DiscoveryPeerMemory() = default;

  /** @brief Whether the pair is remembered, expired or not yet pruned included. */
  [[nodiscard]] bool isKnown( const QUuid& uuid, const QByteArray& signing_key ) const;

  /** @brief Whether counter is not above the last one accepted from the pair: a repeat or a replay, dropped before any verify. */
  [[nodiscard]] bool isStale( const QUuid& uuid, const QByteArray& signing_key, quint64 counter ) const;

  /**
   * @brief Records a verified Announce.
   * @param uuid The announcing node.
   * @param signing_key The key the Announce was verified with; with uuid, the pair its memory is kept for.
   * @param counter The Announce's counter: one not above the last accepted from that pair is a repeat or a replay.
   * @param interface_index The interface it arrived on.
   * @param validity_secs The T it declared, clamped here to [min_validity_secs, max_validity_secs] -- our bounds, never the sender's.
   * @param now_msecs Monotonic milliseconds.
   * @param min_validity_secs The lower bound of the clamp (AnnounceConfig).
   * @param max_validity_secs The upper bound of the clamp (AnnounceConfig).
   * @return What it was for that pair.
   */
  Heard noteAnnounce( const QUuid& uuid, const QByteArray& signing_key, quint64 counter, int interface_index, quint32 validity_secs,
                      qint64 now_msecs, int min_validity_secs, int max_validity_secs );

  /**
   * @brief Records whether the pair's Announce just noted was in sight of ours (CircleSight), and what it declared.
   *
   * **A pair that comes into sight is owed a dial**: its earlier Announces
   * were heard and dialed nobody, so the next one is a renewal, which
   * alone never asks for a dial -- whichever side's circles changed.
   *
   * @param uuid The announcing node.
   * @param signing_key The key its Announce was verified with; with uuid, the pair looked up.
   * @param declared Its circles and node class, kept for judgeSightAgain().
   * @param in_sight Whether the circles it declared put it in sight of ours.
   * @return True when the pair's previous Announce was out of sight (or judgeSightAgain() found it so) and this one is in sight; false for a pair not remembered.
   */
  bool noteSight( const QUuid& uuid, const QByteArray& signing_key, const CircleSight::Facts& declared, bool in_sight );

  /**
   * @brief Our own circles changed: every pair whose last Announce is out of their sight now counts as out of sight.
   *
   * **Never the other way**: a pair that comes into sight by our change
   * stays marked out of sight, so that its next Announce -- in sight --
   * is the one that dials it, as when its own circles change. Without
   * this, a pair in sight before our change and again in sight at its
   * next Announce (both sides changed in between) would never be dialed.
   * @param local Our new circles and node class.
   * @param circles_count_on Whether circles count on a local interface (CircleNetworkRule): a pair last heard where they do not is in sight whatever either side's circles; empty, they count everywhere.
   */
  void judgeSightAgain( const CircleSight::Facts& local, const std::function<bool( int )>& circles_count_on = {} );

  /** @brief The signing keys remembered for uuid whose last counter is below counter: the only ones a Bye with that counter may be verified against. */
  [[nodiscard]] QList<QByteArray> byeCandidateKeys( const QUuid& uuid, quint64 counter ) const;

  /** @brief Records a verified Bye: the pair stops counting as heard, and counter is its last one. */
  void noteBye( const QUuid& uuid, const QByteArray& signing_key, quint64 counter );

  /** @brief N_local: the largest number of live, not withdrawn pairs heard on one local interface. */
  [[nodiscard]] int heardPeers( qint64 now_msecs ) const;

  /** @brief Forgets every pair whose expiry has passed. */
  void prune( qint64 now_msecs );

  /** @brief Forgets everything -- the network thread stops. */
  void clear() noexcept;

  /** @brief How many pairs are remembered, live or not. */
  [[nodiscard]] int size() const noexcept;

private:
  /**
   * @struct Entry
   * @brief One pair's memory.
   */
  struct Entry
  {
    quint64 lastCounter{ 0 };
    int interfaceIndex{ 0 };
    qint64 expiresAtMsecs{ 0 };
    bool withdrawn{ false }; /**< A Bye came after the last Announce. */
    bool outOfSight{ false }; /**< The last Announce was out of sight (noteSight()), or our circles changed out of its (judgeSightAgain()). */
    CircleSight::Facts declared; /**< What the last Announce declared -- one wire-bounded list. */
  };

  QHash<QUuid, QHash<QByteArray, Entry>> m_entries; /**< uuid -> signing key -> entry; bounded as the class comment says. */
  int m_size{ 0 };
};

#endif // MM_DISCOVERYPEERMEMORY_H
