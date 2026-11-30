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

#ifndef MM_SMARTANNOUNCESCHEDULE_H
#define MM_SMARTANNOUNCESCHEDULE_H

#include "AnnounceConfig.h"
#include "DiscoveryPeerMemory.h"

#include <QList>
#include <QtGlobal>

#include <functional>
#include <optional>

/**
 * @class SmartAnnounceSchedule
 * @brief Decides when this node's next Announce leaves, with which validity and flag, and when a newcomer is answered.
 *
 * The sender's life cycle as one policy that never sends anything itself:
 * PresenceAnnouncer asks takeDue() and sends what it is told.
 *
 * * **The start burst**: three Announces, at once and after ~1 and ~3 s
 *   (each offset jittered), the first flagged "new here" -- broadcast gets
 *   lost. start() runs it again on a wake-up, the
 *   network back or a change of our own addresses.
 * * **The renewal**: P = max( P_min, N_local / domain budget ), each renewal
 *   at P x random [jitter %, 100 %]. N_local comes from the caller at every
 *   takeDue() (DiscoveryPeerMemory::heardPeers()).
 * * **The validity**: T = factor x P, declared in every Announce.
 *   **P at most doubles from one renewal to the next**: with a factor of 3
 *   that is what keeps "renewed twice more inside any T declared" true by
 *   construction when the domain grows (the next two gaps are at most P and
 *   2P, together 3P = T). A falling P is always safe.
 * * **An immediate Announce** (a profile change, "search users") at most once
 *   per cooldown; a request too soon is coalesced into one deferred send,
 *   never lost. The burst and the renewals are the schedule's own and never
 *   wait for it.
 * * **The bootstrap answer**: answersNewcomer() and bootstrapDelayMsecs().
 *
 * **Deliberately never scaled by the effort level**: the budget is the
 * broadcast domain's, a collective cost.
 */
class SmartAnnounceSchedule
{
public:
  /** Milliseconds on a monotonic clock. */
  using MonotonicClock = std::function<qint64()>;
  /** A uniformly random value in [0, bound); bound is at least 1. */
  using RandomBelow = std::function<quint32( quint32 bound )>;

  /**
   * @struct Due
   * @brief One Announce to send now.
   */
  struct Due
  {
    quint32 validitySecs{ 0 }; /**< T to declare. */
    bool newHere{ false };     /**< The "new here" flag: the first Announce of a start burst only. */
  };

  SmartAnnounceSchedule( const AnnounceConfig& config, MonotonicClock clock, RandomBelow random );

  /** @brief Replaces the numbers; a period already chosen stays until the next renewal. */
  void setConfig( const AnnounceConfig& config );

  /**
   * @brief Starts, or starts again, the burst: the first Announce is due at once. The period is kept, so a restart does not reset the doubling.
   *
   * **A burst still running absorbs a new start** (until its third entry is
   * due): a resume and the address change it brings arrive together, and
   * each would otherwise send its own "new here" at once.
   */
  void start();

  /** @brief Nothing is due any more until start() -- after a Bye. */
  void stop() noexcept;

  /** @brief Whether Announces are being scheduled: between start() and stop(). */
  [[nodiscard]] inline bool isRunning() const noexcept;

  /**
   * @brief Asks for one Announce as soon as the cooldown allows.
   * @param new_here Flag it "new here": a search ("search users") asks every peer not connected to dial us, where a profile change only informs.
   * @return True if it is due at once; false if it was deferred (coalesced with any earlier deferral, the flag kept if either asked for it) or the schedule is not running.
   */
  bool requestImmediate( bool new_here = false );

  /**
   * @brief The Announce due now, if any, and the schedule advanced past it.
   * @param heard_peers N_local: the peers heard first-hand on our most crowded interface.
   * @return The Announce to send, or nothing if none is due yet.
   */
  [[nodiscard]] std::optional<Due> takeDue( int heard_peers );

  /** @brief Milliseconds until something is due (0: now), or -1 when nothing is scheduled. */
  [[nodiscard]] qint64 msecsUntilDue() const;

  /** @brief The period of the last Announce sent, in milliseconds (0 before the first). */
  [[nodiscard]] inline qint64 periodMsecs() const noexcept;

  /**
   * @brief Whether an accepted Announce is answered with ours in unicast (the bootstrap answer).
   *
   * Only one flagged "new here" from a pair we did not know or a node that
   * started again (a new high half of its counter): a node waking up while
   * we still hold its claim needs nothing from us, and after a switch
   * reboot every node flags "new here" at once -- answering all of them
   * would be N^2 unicasts on the domain.
   */
  [[nodiscard]] static bool answersNewcomer( bool new_here, DiscoveryPeerMemory::Heard heard ) noexcept;

  /**
   * @brief Whether an accepted Announce is a reason to dial its sender (the dial itself is still deduplicated and budgeted).
   *
   * **Only what calls for a dial**: a peer heard for the
   * first time or started again, or one flagged "new here" -- its start
   * burst, its return from a suspend or a network change, its search.
   * **A renewal is lease upkeep, not a call to dial**: dialing on every
   * one would turn each peer that refuses us or cannot be reached over
   * TCP into a dial every period (dials saturated networks,
   * announcements never did). Re-dialing a peer whose link died is not
   * built (DialReason::Redial has no emitter): a link that timed out with
   * both peers alive is rebuilt when one of them starts, returns, changes
   * address or searches.
   */
  [[nodiscard]] static bool dialsAnnouncer( bool new_here, DiscoveryPeerMemory::Heard heard ) noexcept;

  /** @brief The random delay before that answer: [0, heard_peers / bootstrap rate) seconds, so a domain's answers arrive spread. */
  [[nodiscard]] qint64 bootstrapDelayMsecs( int heard_peers ) const;

private:
  [[nodiscard]] qint64 jittered( qint64 msecs ) const;
  [[nodiscard]] qint64 targetPeriodMsecs( int heard_peers ) const noexcept;

  AnnounceConfig m_config;
  MonotonicClock m_clock;
  RandomBelow m_random;

  bool m_isRunning{ false };
  qint64 m_nextRenewalAtMsecs{ -1 };      /**< The next burst entry or renewal; -1 when none. */
  QList<qint64> m_burstRemainingAtMsecs;  /**< The start burst's entries still to send after the next one, ascending. */
  bool m_nextIsBurstEntry{ false };       /**< m_nextRenewalAtMsecs is a burst entry, not a renewal: the burst is running. */
  bool m_newHerePending{ false };
  qint64 m_periodMsecs{ 0 };

  bool m_immediatePending{ false };
  bool m_immediateDeferred{ false };
  qint64 m_lastImmediateAtMsecs{ -1 };
};

// Inline Functions
inline bool SmartAnnounceSchedule::isRunning() const noexcept { return m_isRunning; }
inline qint64 SmartAnnounceSchedule::periodMsecs() const noexcept { return m_periodMsecs; }

#endif // MM_SMARTANNOUNCESCHEDULE_H
