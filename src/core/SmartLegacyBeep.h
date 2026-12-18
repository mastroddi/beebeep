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

#ifndef MM_SMARTLEGACYBEEP_H
#define MM_SMARTLEGACYBEEP_H

#include "NetworkAddress.h"

#include <QHash>
#include <QSet>
#include <QString>

/**
 * @class SmartLegacyBeep
 * @brief Decides when the old BeeBEEP 5.x `BEE-BEEP` datagram goes out again, whom it answers, and whether a 5.x was heard on the wire this run.
 *
 * A 5.x dials whoever it hears in a `BEE-BEEP`, and broadcasts its own only
 * when it starts (or when its user searches). A node that started first
 * under a network password never dials a 5.x it only heard of, so without
 * a datagram of ours after the 5.x's start the two never link. The beep
 * repeats every period, each wait drawn between jitter_min_percent and
 * 100 % of it, so computers switched on together drift apart at once.
 *
 * **A datagram heard counts only from an address no native Announce came
 * from**: every new-generation node sends a `BEE-BEEP` beside its start's
 * Announce, so a plain "heard one" would set every node of an office
 * beeping for good. Kept in memory for the run, never persisted; every
 * list is bounded. It also decides which datagram heard gets ours back
 * (mayAnswer()): a 5.x only heard is answered, never dialed.
 */
class SmartLegacyBeep
{
public:
  /** @brief The most addresses remembered as having sent a `BEE-BEEP` with no Announce; past it a new one is not kept. */
  static constexpr int c_maxOldSources = 256;
  /** @brief The most addresses remembered as having sent a native Announce; past it a new one is not kept. */
  static constexpr int c_maxNativeSources = 1024;

  /**
   * @brief Sets the period and its jitter, and starts the wait again from now.
   * @param period_secs The period in seconds (ticks); 0 never beeps.
   * @param jitter_min_percent Each wait is the period times a random share in [this, 100] %; clamped to 1..100.
   * @param answer_sources_max The most sources answered within one period (mayAnswer()); at least 1.
   */
  void setConfig( int period_secs, int jitter_min_percent, int answer_sources_max );

  /** @brief Starts the wait for the next beep from now: a start's own burst has just carried one. */
  void restart();

  /** @return True when a beep is due on this tick; the next wait is then drawn. */
  [[nodiscard]] bool onTick();

  /** @brief A `BEE-BEEP` arrived from address: a 5.x heard, unless a native Announce came from there. */
  void noteOldDatagramFrom( const NetworkAddress& address );

  /** @brief A native Announce was accepted from address: what it sent as a `BEE-BEEP` was a new-generation node's. */
  void noteNativeAnnounceFrom( const NetworkAddress& address );

  /** @return True when a `BEE-BEEP` came this run from an address that sent no native Announce. */
  [[nodiscard]] bool hasHeardOldGeneration() const noexcept { return !m_oldSources.isEmpty(); }

  /**
   * @brief Whether a `BEE-BEEP` heard from address gets ours back now; true takes the answer.
   *
   * **One answer per source per period** (60 s while the period is 0), none to an address a native Announce came
   * from: two new-generation nodes that never link -- out of each other's sight, or under different passwords --
   * would otherwise answer each other's answer for ever. A native announcer is one whose Announce verified (and,
   * under a password, opened under ours). At most answer_sources_max held: when full, nobody new is answered until
   * one's period lapses -- never the oldest pushed out, or forged sources would buy more beeps.
   * @param address The source and the listener port its datagram names.
   * @param now_msecs The monotonic time now.
   */
  [[nodiscard]] bool mayAnswer( const NetworkAddress& address, qint64 now_msecs );
  /**
   * @brief A 5.x HELLO came from host -- a handshake completed, or refused for the network password: what was answered
   * there is forgotten, so its next datagram -- a restart -- is answered at once.
   *
   * **This computer is one host**: a 5.x here broadcasts from a LAN address of ours and may be linked at loopback, or
   * the reverse, so a host among own_addresses, or loopback, clears every one of them.
   *
   * A real 5.x is proven by it; two new-generation nodes never send one, so the bound against their loop holds.
   */
  void forgetAnsweredHost( const QHostAddress& host, const QList<QHostAddress>& own_addresses = {} );
  /** @brief Forgets what was heard and answered: the network stopped. */
  void forgetHeard();

  /** @return The ticks left before the next beep; -1 while the period is 0. */
  [[nodiscard]] int ticksLeft() const noexcept { return m_ticksLeft; }

private:
  /** @brief Draws the next wait, or -1 while the period is 0. */
  void drawNextWait();

  int m_periodSecs{ 0 };
  int m_jitterMinPercent{ 100 };
  int m_answerSourcesMax{ 256 };
  int m_ticksLeft{ -1 };
  QSet<QString> m_oldSources;    /**< Addresses (NetworkAddress::toString()) a `BEE-BEEP` came from, no Announce from them. */
  QSet<QString> m_nativeSources; /**< Addresses a native Announce came from. */
  /** @brief One source answered. */
  struct Answered
  {
    QHostAddress host;   /**< Its host, for forgetAnsweredHost(). */
    qint64 atMsecs{ 0 }; /**< When. */
  };
  QHash<QString, Answered> m_answered; /**< Sources answered this period (NetworkAddress::toString()). */
};

#endif // MM_SMARTLEGACYBEEP_H
