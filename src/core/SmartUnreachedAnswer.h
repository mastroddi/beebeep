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


#ifndef MM_SMARTUNREACHEDANSWER_H
#define MM_SMARTUNREACHEDANSWER_H

#include "NetworkAddress.h"

#include <QHash>
#include <QByteArray>

/**
 * @class SmartUnreachedAnswer
 * @brief Decides when a peer heard but never reached gets our Announce back by unicast, so a side whose firewall keeps every dial out can still meet us.
 *
 * A side behind a firewall that drops whatever comes in (Windows' portable
 * zip, the prompt cancelled; an antivirus) hears nobody and is dialed in
 * vain; it can only dial out. Its Announce reaches us, our dial to it ends
 * with no handshake, and a renewal is never answered (the newcomer's
 * answer is for "new here" only). This answers it: a unicast to the
 * datagram's source, which such a firewall commonly lets in as the reply
 * to its own broadcast; the blocked side then hears a pair new to it and
 * dials out.
 *
 * **Only a pair that is unreached for a fact**: our own dial toward its
 * announced address ended with no handshake (refused, unreachable, timed
 * out, closed before the hello -- never our own block), and no link to it
 * came up since. **At most one answer per interval**, and only in reply to
 * an Announce of its own: nothing is sent on a timer. **Each answer that
 * brings no link doubles the interval**, from unreachedAnswerSecs up to
 * unreachedAnswerMaxSecs: a firewall that never lets the answer in costs one
 * datagram an hour. **A start resets it** ("new here": the pair is dialed
 * again, and judged again), and so does a link, which ends the unreached
 * state; losing that link later starts from the first interval.
 *
 * Decides, never acts: PresenceAnnouncer tells it what was heard, what the
 * dials ended in and which links came up, and sends what it says. One
 * entry per Announce id heard, forgotten once not heard for the longest validity.
 * Owned by PresenceAnnouncer on the network thread.
 */
class SmartUnreachedAnswer
{
public:
  SmartUnreachedAnswer() = default;

  /**
   * @brief Sets the intervals and how long an entry outlives its last Announce.
   * @param first_secs The first interval; 0 answers nobody.
   * @param max_secs The longest interval the doubling reaches.
   * @param forget_msecs An entry not heard for this long is dropped (the longest validity we accept).
   */
  void setConfig( int first_secs, int max_secs, qint64 forget_msecs ) noexcept;

  /**
   * @brief An Announce of the id was accepted from address (its source host and announced listen port).
   *
   * "New here" resets the entry: that start is dialed again and judged again.
   */
  void noteHeard( const QByteArray& id, const NetworkAddress& address, bool new_here, qint64 now_msecs );

  /** @brief Our dial toward address ended on the wire with no handshake: every id heard there is unreached, at the first interval unless it already was. */
  void noteDialFailed( const NetworkAddress& address );

  /** @brief A link to the id's peer came up: no longer unreached, and a later loss starts from the first interval. */
  void noteLinked( const QByteArray& id );

  /** @brief A Bye of the id: forgotten. */
  void forget( const QByteArray& id );

  /**
   * @brief Checks whether the id's Announce, just heard, is answered now; when it is, the next one waits the interval and the interval doubles.
   * @return False for a pair not unreached, answering off, or before its interval.
   */
  [[nodiscard]] bool answersNow( const QByteArray& id, qint64 now_msecs );

  /** @return How many pairs are unreached now: the spread of their answers counts them, as a newcomer's counts the peers heard. */
  [[nodiscard]] int unreachedCount() const noexcept;

  /** @return How many ids it holds. */
  [[nodiscard]] inline int size() const noexcept { return static_cast<int>( m_entries.size() ); }

private:
  /**
   * @struct Entry
   * @brief What is known of one Announce id.
   *
   * **Deliberately bare camelCase fields**: a plain data holder, private to this class.
   */
  struct Entry
  {
    NetworkAddress address;   /**< Where its last Announce said it listens. */
    qint64 lastHeardMsecs{ 0 };
    bool unreached{ false };
    qint64 intervalMsecs{ 0 }; /**< The wait after the next answer. */
    qint64 nextAtMsecs{ 0 };   /**< No answer before this. */
  };

  void dropOld( qint64 now_msecs );

  qint64 m_firstMsecs{ 60000 };
  qint64 m_maxMsecs{ 3600000 };
  qint64 m_forgetMsecs{ 900000 };
  qint64 m_lastSweepMsecs{ 0 };
  QHash<QByteArray, Entry> m_entries;
};

#endif // MM_SMARTUNREACHEDANSWER_H
