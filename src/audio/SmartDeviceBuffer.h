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

#ifndef MM_SMARTDEVICEBUFFER_H
#define MM_SMARTDEVICEBUFFER_H

#include <QtGlobal>

#include <array>

/**
 * @class SmartDeviceBuffer
 * @brief Decides when a sound device's stream is underfed and how large a buffer to start it again with.
 *
 * What a playback or capture backend asks of its stream becomes the
 * stream's buffer at the sound server, and **a buffer below the server's
 * quantum underfeeds the stream**: a speaker that plays a fraction of real
 * time, a microphone that delivers a fraction of it. The quantum is the
 * server's to choose -- a Bluetooth headset, a power-saving profile or
 * another stream can hold it at 170 ms -- and nothing tells an application
 * what it is. What a call can see is the device's rate: the samples it took
 * or gave since its start against the time that passed.
 *
 * **The first judgement comes sooner** (firstWindowMsecs after the
 * device's first movement, then every windowMsecs): a stream started
 * below the server's quantum moves half of real time or less, plain within
 * a second, and every second of it is heard.
 *
 * Once a window of windowMsecs, a device that moved **some samples but
 * fewer than belowPercent of real time since its start, even counting one
 * more of its batches** is underfed (a device that moves 340 ms at a time
 * can be a whole batch short of the clock without being late). **Since its
 * start, not over the last window**: the batch of slack shrinks against
 * the time that passed, so a device short by a few percent is found within
 * seconds -- over a 3 s window a 170 ms batch alone was 5.7 % of slack, and
 * a microphone at 91 % passed for fed. **From its first movement, not its
 * start()**: a device that takes a moment to open its stream has not been
 * underfed meanwhile, and judging the wait would grow a fed device. the answer is twice
 * its buffer, at most maxMsecs, and the caller starts it again with that.
 * A crystal is 0.01-0.1 % off, and the batch of slack covers where the
 * window's ends fall, so the threshold can sit close to real time: a
 * microphone at 82 % (a 160 ms buffer against a 170 ms quantum) is
 * underfed, and is heard as one frame in five concealed. **A device that moved nothing is not
 * judged here**, nor one that moved nothing since the last judgement: it
 * has stopped or stalled, which a backend's stopped
 * handler reports and a larger buffer would not cure. At the maximum, the
 * device is left as it is: an administrator's number is the last word.
 *
 * **A device is also judged by its deliveries** (noteDelivery(): the
 * microphone's deliveries, the speaker's pulls): what came after its first delivery
 * against the time to its last one -- both ends on a delivery, so a
 * periodic device reads exactly its batch against its period, and needs no
 * batch of slack. A microphone held at a 170.7 ms quantum with a 160 ms
 * buffer delivers its whole buffer each time, 93.7 % of real time: the
 * batch of slack hid that for 12-14 s, the far end concealing about a frame
 * in six meanwhile; by its deliveries it is found at the first judgement,
 * once at least minDeliveries came after the first. **And grown in one
 * step**: to the smallest doubling of its buffer that holds the median
 * interval between its deliveries -- the server's period -- so 160 ms
 * delivered every 170.7 goes to 320 at once. **Deliberately the median**:
 * a single stall among regular deliveries leaves it at the device's period,
 * so a stall grows the buffer once, to twice, as the rate since its start
 * would. **Reads closer than burstGapMsecs are one batch**: a sound
 * server may hand one quantum over in two reads back to back, and their
 * 0.4 ms would otherwise be half the intervals the median is taken from.
 *
 * Pure: no clock, no device -- the caller says when and how much.
 */
class SmartDeviceBuffer
{
public:
  /**
   * @param window_msecs How long a device is watched between two judgements.
   * @param first_window_msecs How long before the first judgement after a (re)start: shorter, as an underfed start is plain.
   * @param below_percent The share of real time under which it is underfed.
   * @param max_msecs The largest buffer it is ever given.
   * @param min_deliveries The deliveries after the first that a judgement by deliveries needs.
   * @param burst_gap_msecs Deliveries closer than this are one batch handed over in pieces; 0 merges none.
   */
  SmartDeviceBuffer( int window_msecs, int below_percent, int max_msecs, int first_window_msecs, int min_deliveries, int burst_gap_msecs );

  /** @brief The device (re)started at now_msecs with a buffer of buffer_msecs; its samples count from 0. */
  void started( double now_msecs, int buffer_msecs );

  /** @brief The device delivered (a microphone) or pulled (a speaker) frames at now_msecs, all at once. */
  void noteDelivery( double now_msecs, int frames );

  /**
   * @brief What the device has moved since started(), at now_msecs: the buffer to start it again with, or 0 to leave it.
   * @param now_msecs The caller's monotonic clock in milliseconds, the one started() and noteDelivery() were given.
   * @param frames_since_start Every frame the device has delivered or pulled since started() (a running total, not a delta).
   * @param batch_frames The most the device moved at once: one batch of slack against the window's end.
   *
   * A non-zero answer is counted (growths()); call started() once the device runs with it.
   */
  [[nodiscard]] int grownBufferMsecs( double now_msecs, qint64 frames_since_start, int batch_frames );

  [[nodiscard]] int bufferMsecs() const noexcept { return m_bufferMsecs; }
  /** @brief Times the device was found underfed and given a larger buffer. */
  [[nodiscard]] int growths() const noexcept { return m_growths; }
  /** @brief The share of real time the device moved since its start, at the last judgement, in percent; -1 before the first. */
  [[nodiscard]] double lastRatePercent() const noexcept { return m_lastRatePercent; }

private:
  /** @brief The intervals between deliveries kept for their median: the latest ones. */
  static constexpr int c_intervalsKept = 64;

  /** @brief The median of the intervals kept between deliveries, in msecs; 0 with none. */
  [[nodiscard]] double medianIntervalMsecs() const;

  int m_windowMsecs;
  int m_firstWindowMsecs;
  bool m_judgedOnce = false;   ///< A judgement since the last (re)start: the window from now on
  int m_belowPercent;
  int m_maxMsecs;
  int m_bufferMsecs = 0;
  bool m_started = false;
  double m_startMsecs = 0.0;   ///< When the device was first seen moving
  double m_judgedMsecs = 0.0;
  qint64 m_startFrames = 0;    ///< What it had moved by then
  qint64 m_judgedFrames = 0;   ///< What it had moved at the last judgement
  bool m_moving = false;
  int m_growths = 0;
  double m_lastRatePercent = -1.0;
  int m_minDeliveries;
  int m_burstGapMsecs;
  double m_startedMsecs = 0.0;     ///< The last (re)start: a delivery before it is the old stream's
  bool m_delivered = false;        ///< A delivery since the last (re)start: the first is the edge
  double m_edgeMsecs = 0.0;        ///< When the first delivery came
  double m_burstMsecs = 0.0;       ///< When the latest batch began: intervals run from one to the next
  double m_lastDeliveryMsecs = 0.0;
  qint64 m_framesAfterEdge = 0;    ///< What the deliveries after the first brought
  int m_deliveriesAfterEdge = 0;
  std::array<double, c_intervalsKept> m_intervals{}; ///< The latest intervals between deliveries, a ring
  int m_intervalsCount = 0;
};

#endif // MM_SMARTDEVICEBUFFER_H
