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

#ifndef MM_SMARTPLAYOUTFILL_H
#define MM_SMARTPLAYOUTFILL_H

#include <QtGlobal>

#include <deque>

/**
 * @class SmartPlayoutFill
 * @brief Decides how many ticks of PCM a playout writes into its ring now -- one, none, or a few more -- so the sound device always finds a whole batch and never much more.
 *
 * The playout writes one tick of samples per tick of its own steady clock;
 * the device takes a batch at each of its pulls. What each pull left in
 * the ring is its **margin**: the samples the ring held before it, less
 * the samples it asked for. Because the ticks write at a steady rate, a
 * pull's margin moves exactly as the device's timing does: a pull that
 * comes 10 ms early leaves 10 ms less. So the floor that matters is **the
 * lowest margin of the device's recent pulls** -- those of the last two
 * windows, at most c_history -- each corrected by the ticks added or
 * skipped since it was seen: the earliest phase the device has shown, not
 * only the last window's. Two windows, not longer: a device drifting slow
 * keeps its old low margins for as long as they are remembered, and the
 * ring holds that much more.
 *
 * - **Short**: a pull left less than marginFrames. The ticks that bring the
 *   lowest margin back to marginFrames are written at once, besides this
 *   tick's own (added()). The device's first pulls, its batch growing,
 *   a device clock running fast.
 * - **Long**: windowMsecs since the last correction, at least
 *   c_minWindowPulls pulls, and the lowest margin still above marginFrames
 *   plus a tick and a half: this tick is skipped, and as many after it as
 *   whole ticks stand above marginFrames (skipped()). The batch shrinking
 *   (all of the excess at once), a device clock running slow (a tick now
 *   and then).
 *
 * Between the two the ring is left alone: that band is wider than one
 * tick, the most a margin moves as the two clocks' phases slide, so it
 * never oscillates.
 *
 * **Deliberately whole ticks, never resampling**: a tick added or skipped
 * moves when the jitter buffer is next asked for a frame, and the jitter
 * buffer already turns a frame too many or too few into one trim or one
 * stretch -- the same 20 ms correction that absorbs the two ends' clocks.
 * A device's crystal is 0.01-0.1 % off ours: one tick in 10 to 100 s.
 *
 * **A short pull owes nothing**: the device played silence for what it
 * lacked and the ring is empty, so the next pull finds exactly what the
 * ticks wrote since; its margin counts as 0, never as a debt (which would
 * overfill the ring by a whole batch at the device's first pull).
 *
 * Pure: no clock, no I/O -- the caller says when.
 */
class SmartPlayoutFill
{
public:
  /** @brief Pulls since the last correction, as well as windowMsecs, before a long ring is trimmed. */
  static constexpr int c_minWindowPulls = 3;
  /** @brief The most pulls whose margins the floor is read from (of the last two windows). */
  static constexpr int c_history = 50;

  /**
   * @param tick_frames Samples one tick writes.
   * @param margin_frames The least a pull should leave in the ring.
   * @param window_msecs The least time between two corrections of a long ring.
   */
  SmartPlayoutFill( int tick_frames, int margin_frames, int window_msecs );

  /** @brief One pull of the device, at at_msecs: it asked for frames and the ring held fill_before. */
  void notePull( double at_msecs, int frames, int fill_before );

  /**
   * @brief How many ticks to write now (0, 1 or more), given the room the ring has left.
   * @param now_msecs The time of this tick, on the same clock as the pulls.
   * @param free_frames Samples the ring can still take: never more ticks than fit.
   */
  [[nodiscard]] int ticksToWrite( double now_msecs, int free_frames );

  /** @brief A new device pulls from now on (started again, another one): its timing is not the old one's, the history starts again. */
  void newDevice() noexcept;

  /** @brief Ticks written besides the tick's own, for a short ring. */
  [[nodiscard]] qint64 added() const noexcept { return m_added; }
  /** @brief Ticks not written, for a long ring or a full one. */
  [[nodiscard]] qint64 skipped() const noexcept { return m_skipped; }
  /** @brief The lowest margin of the history as it stands now, corrected; 0 before the first pull. */
  [[nodiscard]] int lowestMarginFrames() const noexcept;

private:
  void corrected( double now_msecs );

  int m_tickFrames;
  int m_marginFrames;
  int m_windowMsecs;
  struct Seen
  {
    double atMsecs = 0.0;
    qint64 margin = 0; ///< The pull's margin less m_offset when it was seen
  };

  std::deque<Seen> m_history;
  qint64 m_offset = 0;              ///< Samples added less samples skipped so far: what a past margin would be worth now
  double m_correctedMsecs = -1.0;   ///< When the last correction was made (or the first pull seen)
  int m_pullsSinceCorrection = 0;
  bool m_short = false;
  int m_skipDebt = 0;               ///< Ticks still to skip of a long ring's trim
  qint64 m_added = 0;
  qint64 m_skipped = 0;
};

#endif // MM_SMARTPLAYOUTFILL_H
