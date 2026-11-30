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

#ifndef MM_JITTERBUFFER_H
#define MM_JITTERBUFFER_H

#include "AudioClock.h"
#include "JitterBufferConfig.h"
#include "JitterBufferCounters.h"

#include <QByteArray>

#include <deque>
#include <map>
#include <vector>

/**
 * @class JitterBuffer
 * @brief Holds the far end's frames long enough to play them at an even pace, whatever the network did to their timing.
 *
 * Frames arrive with the channel's sequence and the sender's clock
 * (insert()); the playout asks for one frame per frame period (pull()) and
 * gets one of four answers: **Frame** (the payload to decode), **Recover**
 * (the next frame's payload, to decode with its forward error correction in
 * place of the missing one), **Conceal** (nothing: the decoder covers the
 * gap) or **Silence** (not started, or fallen silent). The payloads are
 * opaque: decoding is not the buffer's business.
 *
 * **Its target delay adapts**: the transit time of each arrival (arrival
 * minus the sender's clock) less the lowest of the last windowFrames, its
 * 95th percentile, plus one frame, clamped to minMsecs..maxMsecs. A higher
 * target is taken at once; a lower one is let down by lowerStepMsecs every
 * lowerAfterMsecs, so one quiet second does not undo what a jittery one
 * taught.
 *
 * **The depth follows the target, a frame at a time**: a buffer a frame or
 * more above target for lowerAfterMsecs -- or more than dropAboveMsecs
 * above it for dropAfterMsecs, a burst after a pause -- drops one frame per
 * period until it is back at target; one a frame or more short of it for
 * lowerAfterMsecs gets one extra conceal. That is also how the two
 * devices' clocks drifting apart is absorbed: at 20 ms granularity, never
 * by resampling the stream.
 *
 * **A depth that swings by more than the target explains is a batch**: a
 * microphone (or a sound server) that hands over 170 ms at once sends
 * those frames back to back, each stamped as it is sent, so the transit
 * never varies and the target stays at its floor -- but the frames held
 * rise by a batch at each arrival and fall a frame a pull until the next,
 * the trough within a frame of empty and the late ones concealed. So over
 * every lowerAfterMsecs the lowest and highest depth are kept: when they
 * lie further apart than the target plus a frame and the lowest is a frame
 * or more short of the target, one extra conceal -- until the trough, not
 * the depth, holds the target. **Deliberately the depth's, not a clock's**:
 * a frame's capture time on the wire taught the target the batch but left
 * the trough where it was. A drain under such a swing drops only what the
 * trough holds over the target, never down to the target from a peak.
 *
 * **Deliberately pure**: no I/O, no event loop, the clock injected -- the
 * tests drive ten minutes of frames in milliseconds.
 *
 * **Running dry** (nothing held at all): up to maxConcealFrames conceals,
 * then Silence until the buffer holds its target again. Those conceals'
 * turns are handed back when it falls silent, so the frames of a stall
 * that arrive afterwards are played, not dropped as late.
 *
 * **A new path starts its statistics again** (restartStatistics()): frames
 * that came another way -- a TCP fallback held up behind other work, then
 * the direct UDP path -- would keep the old path's variation in the window
 * for windowFrames and let the target down a step at a time, twenty seconds
 * of a delay the new path never needed. Until the new path has filled a
 * window the target is its measurement, up or down; the frames held and the
 * playout stay, and the depth follows the target down as it always does.
 * **Deliberately only the newest frames teach meanwhile**: the old path's
 * last frames still arrive after the switch, overtaken by the new path's,
 * and a handful of them in a small window would be its 95th percentile.
 * The new path's own reordered frames are left out with them, for that
 * window only.
 *
 * **It counts media time, not frames** (LIVE_WIRE W4): each frame carries
 * its own duration, from 2.5 to 120 ms, so a sender may change its packet
 * duration mid-call. The depth is the sum of the held frames' durations,
 * a missing one counted at the newest frame's; the target's "one frame"
 * and the depth's steps are the newest frame's duration. A frame that says
 * none (an unknown codec) takes the newest known one, the configuration's
 * frameMsecs before any.
 *
 * Sequences wrap at 2^32 (serial-number arithmetic); every container is
 * bounded (maxFrames, windowFrames).
 */
class JitterBuffer
{
public:
  /** @brief What pull() asks the playout to do for one frame period. */
  enum class PullKind
  {
    Frame,
    Recover,
    Conceal,
    Silence
  };

  /** @brief One pull()'s answer: the kind and, for Frame and Recover, the payload. */
  struct PullResult
  {
    PullKind kind = PullKind::Silence;
    QByteArray payload;
    quint32 sequence = 0; ///< The frame played, recovered or concealed; 0 for Silence.
  };

  explicit JitterBuffer( const JitterBufferConfig& config, AudioClock clock = monotonicMsecs );

  /** @brief The configuration in use, after clamping. */
  [[nodiscard]] const JitterBufferConfig& config() const noexcept { return m_config; }

  /** @brief Takes one frame as it arrives: sequence and sender_msecs as the channel stamped them, the arrival read from the clock now. */
  void insert( quint32 sequence, qint64 sender_msecs, const QByteArray& payload );

  /**
   * @brief Takes one frame that arrived at arrival_msecs on this buffer's clock, perhaps a little earlier than now.
   *
   * **The arrival is the socket's, not the insert's**: a frame queued between the thread that read it and the one that plays (a call's
   * ring, drained at each pull) counts its transit from when it was read, so the statistics see the network, not the queue.
   * @param sequence The channel's sequence number of the frame; it wraps at 2^32.
   * @param sender_msecs The sender's clock when it sent the frame: with the arrival, the frame's transit.
   * @param payload The frame as received, opaque to the buffer: what pull() hands back to decode.
   * @param arrival_msecs When the frame was read from the socket, on this buffer's clock (now()).
   * @param duration_msecs The frame's media duration; 0 when unknown (the newest known one is taken).
   */
  void insert( quint32 sequence, qint64 sender_msecs, const QByteArray& payload, qint64 arrival_msecs, int duration_msecs = 0 );

  /** @brief This buffer's clock now: an arrival for insert(). */
  [[nodiscard]] qint64 now() const { return m_clock(); }

  /** @brief The newest frame's duration: what a missing frame and a conceal count as. */
  [[nodiscard]] int frameMsecs() const noexcept { return m_frameMsecs; }

  /** @brief Says what to play for the next frame period. */
  [[nodiscard]] PullResult pull();

  /** @brief True once playout has started, until it falls silent. */
  [[nodiscard]] bool isPlaying() const noexcept { return m_started; }

  /** @brief The delay the buffer aims at now. */
  [[nodiscard]] int targetMsecs() const noexcept { return m_targetMsecs; }

  /** @brief The delay the buffer holds now: the frames from the next to play to the newest held, gaps included. */
  [[nodiscard]] int depthMsecs() const noexcept;

  /** @brief The counters, the target and the depth as they are now. */
  [[nodiscard]] JitterBufferCounters counters() const noexcept;

  /** @brief Forgets every frame, statistic and counter: a new stream. */
  void reset();

  /** @brief The frames now come another way (another transport, another route): what the old one taught is forgotten, the frames held and the playout kept. */
  void restartStatistics();

private:
  [[nodiscard]] qint64 extend( quint32 sequence ) noexcept;
  void learnDelay( qint64 transit_msecs, qint64 now );
  void lowerTargetIfDue( qint64 now );
  [[nodiscard]] bool startIfReady();
  /** @brief Trims an overfull buffer by one frame, or says that a short one is due a stretch (true). */
  [[nodiscard]] bool followTarget( qint64 now );
  /** @brief Notes the depth of this pull in the swing's period; true when a period ends with a batch's trough short of the target. */
  [[nodiscard]] bool swingIsShort( int depth, qint64 now );
  /** @brief Forgets what the depth's rules were timing: a start, a fall into silence, a reset. */
  void forgetFollowing() noexcept;
  [[nodiscard]] PullResult playNext();

  JitterBufferConfig m_config;
  AudioClock m_clock;

  /** @brief A held frame: its payload and its media duration. */
  struct Held
  {
    QByteArray payload;
    int msecs = 0;
  };

  std::map<qint64, Held> m_frames;
  int m_frameMsecs = 0; ///< The newest frame's duration (the configuration's until one says)
  bool m_hasReference = false;
  qint64 m_highestSequence = 0;
  bool m_started = false;
  bool m_hasNextPlay = false;
  qint64 m_nextPlay = 0;
  int m_dryConceals = 0;

  std::deque<qint64> m_transits;
  std::vector<qint64> m_variations;
  bool m_hasPreviousTransit = false;
  qint64 m_previousTransit = 0;
  bool m_relearning = false; ///< Since restartStatistics(), until the new path has filled a window
  int m_targetMsecs = 0;
  int m_measuredTargetMsecs = 0;
  qint64 m_targetChangedAt = 0;

  qint64 m_excessSince = -1;
  int m_excessLowest = 0;
  qint64 m_deficitSince = -1;
  bool m_draining = false;
  int m_drainFrames = 0;
  qint64 m_swingSince = -1;
  int m_swingLowest = 0;
  int m_swingHighest = 0;

  JitterBufferCounters m_counters;
};

#endif // MM_JITTERBUFFER_H
