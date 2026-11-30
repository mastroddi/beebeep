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


#ifndef MM_KEEPALIVECLOCK_H
#define MM_KEEPALIVECLOCK_H

#include <QDateTime>
#include <QElapsedTimer>

/**
 * @class KeepaliveClock
 * @brief When this connection last heard from the peer, and the probe state machine built on that one fact.
 *
 * Owned by ConnectionSocket and by BluetoothConnectionSocket, which had a
 * copy each of the same three members and the same arithmetic.
 *
 * **Only what is read counts**: a write says nothing about the peer --
 * on a frozen machine or a pulled cable the kernel accepts our bytes
 * for minutes -- so neither the Ping decision nor the dead decision may
 * be moved by one. A clock restarted on every write but a Ping would
 * postpone the death of a peer we keep writing to (a gossip
 * announcement, a profile update, a message to a group it belongs to)
 * by another 21 s each time: in a busy mesh a frozen peer would be seen
 * late, or not at all.
 *
 * **And the Ping decision reads the same stamp, not a write stamp.** The
 * two rules are one rule. Keeping "no point pinging a peer we were
 * writing to a moment ago" beside a reads-only death would close healthy
 * links: a peer that is alive but has nothing to say, written to more
 * often than pingIdleMsecs with things nobody answers, would never be
 * pinged, so never Pong, so be declared dead while perfectly well. The
 * other side does not save it either -- it is reading from us all the
 * time, so it is not idle and does not ping us.
 *
 * **Monotonic**: an NTP step, a manual change, a DST bug or a resume
 * with a corrected clock must not make a live connection look silent
 * for 21 s, or a dead one fresh. QDateTime is kept for
 * latestActivityDateTime() alone, which is display, not a decision.
 *
 * **Deliberately owned, not a base class**: ConnectionSocket is a
 * QTcpSocket and BluetoothConnectionSocket is not, so sharing through
 * inheritance would mean a second inheritance root for one of them. As a
 * member it also makes the probe's arithmetic testable with no socket,
 * no event loop and no peer.
 */
class KeepaliveClock
{
public:
  /**
   * @enum ProbeState
   * @brief Where this connection is between "the peer answers" and "the peer is not responding".
   *
   * Explicit values and a trailing sentinel, as any enum that a test or a
   * log compares across versions; it never goes on the wire.
   */
  enum class ProbeState
  {
    Idle = 0,          /**< Nothing is being waited for: either the peer is answering, or nothing has been asked of it. */
    Armed = 1,         /**< A message expecting an answer went out and nothing has been read since; a Ping is due probeSilenceMsecs after it. */
    Probing = 2,       /**< A Ping went out (from the probe above, or from the idle keepalive) and nothing has been read since. */
    NotResponding = 3, /**< The Ping went unanswered for probeSilenceMsecs too: reported once, cleared by the first byte read. */
    NumProbeStates
  };

  KeepaliveClock();

  /** @brief Starts the monotonic clock and counts the peer as heard from right now -- what a completed handshake means. */
  void reset() noexcept;

  /** @brief Records that bytes were read from the peer: the one event that moves every deadline here, and the only way out of NotResponding. */
  void noteRead() noexcept;

  /** @brief Records that a message expecting an answer was written, arming the probe unless one is already running. */
  void noteAnswerExpectingWrite() noexcept;

  /** @brief Records that a Ping went out, whether the probe asked for it or the idle keepalive did. */
  void notePingSent() noexcept;

  /** @brief Milliseconds since the peer was last heard from; 0 before the first reset(). */
  [[nodiscard]] qint64 msecsSinceLastRead() const noexcept;

  /**
   * @brief Milliseconds since the first message expecting an answer was written with nothing read after it; -1 when there is none.
   *
   * **The second dead clock**: the idle one stretches with the keepalive
   * budget, but a link that has read nothing for `keepaliveDeadSilenceMsecs`
   * *after a write that expected an answer* is dead at that unstretched
   * number -- whoever writes to a frozen peer must not wait for the
   * budget. Taken from the first such write, not the latest: a second
   * question does not postpone the first one's deadline.
   */
  [[nodiscard]] qint64 msecsSinceUnansweredWrite() const noexcept;

  /** @brief The wall-clock time of the last read, for display only -- never a decision, see the class comment. */
  [[nodiscard]] QDateTime latestActivityDateTime() const noexcept;

  [[nodiscard]] ProbeState probeState() const noexcept;

  /**
   * @brief Whether a Ping is due right now because a message that expects an answer has gone unanswered.
   *
   * True only in Armed, and only once nothing has been read **since that
   * write** for probe_silence_msecs -- a byte read shortly before the
   * write does not count, which is the difference between measuring the
   * answer and measuring the silence.
   */
  [[nodiscard]] bool probePingIsDue( qint64 probe_silence_msecs ) const noexcept;

  /**
   * @brief Whether the peer has just become "not responding", changing the state so it is reported once and no more.
   *
   * True in Probing when nothing has been read since the Ping for
   * probe_silence_msecs. **Not const**: the transition is the report, and
   * one caller taking it means no other can, which is what keeps a
   * per-tick check from emitting per tick.
   */
  [[nodiscard]] bool takeNotRespondingTransition( qint64 probe_silence_msecs ) noexcept;

  /**
   * @brief Starts a running probe over, as if its write had just happened: Armed, Probing and NotResponding go back to Armed, now.
   *
   * **For two callers**: a late network tick (our own stall -- the Pong
   * may be sitting unread, and every clock ran on while we did not look)
   * forgives instead of condemning, and a report held back while our
   * interface was in "connection problems" is asked again once that
   * state ends. **Never on a NotResponding that was reported**: a
   * recovery is announced only from NotResponding, so restarting one
   * would leave the peer shown as not responding for good -- the caller
   * only restarts what nobody was told. Idle stays Idle.
   */
  void restartProbe() noexcept;

  /** @brief Whether the peer was reported not responding and has not been heard from since. */
  [[nodiscard]] bool isNotResponding() const noexcept;

  /**
   * @brief Whether the peer has just answered after having been reported not responding, so the recovery is reported once.
   *
   * Set by noteRead() and cleared by this call, so it survives however
   * many reads arrive before the next tick looks.
   */
  [[nodiscard]] bool takeRespondingAgainTransition() noexcept;

private:
  /**
   * The one clock behind every deadline. Started by reset() and never
   * restarted, so every stamp below stays comparable -- and monotonic, so
   * no clock change can shorten or lengthen a timeout.
   */
  QElapsedTimer m_monotonicClock;

  qint64 m_lastReadAtMsecs{ 0 };      /**< When the peer was last heard from, on m_monotonicClock. */
  qint64 m_probeStartedAtMsecs{ 0 };  /**< When the probe was armed (the write) or entered Probing (the Ping), on m_monotonicClock. */
  qint64 m_unansweredWriteAtMsecs{ -1 }; /**< The first answer-expecting write since the last read, on m_monotonicClock; -1 when there is none. */

  QDateTime m_latestActivityDateTime; /**< The same instant as m_lastReadAtMsecs, for display only. */

  ProbeState m_probeState{ ProbeState::Idle };
  bool m_respondingAgainPending{ false }; /**< A read cleared a reported NotResponding and nobody has taken the transition yet. */
};

inline KeepaliveClock::ProbeState KeepaliveClock::probeState() const noexcept { return m_probeState; }
inline bool KeepaliveClock::isNotResponding() const noexcept { return m_probeState == ProbeState::NotResponding; }
inline QDateTime KeepaliveClock::latestActivityDateTime() const noexcept { return m_latestActivityDateTime; }

#endif // MM_KEEPALIVECLOCK_H
