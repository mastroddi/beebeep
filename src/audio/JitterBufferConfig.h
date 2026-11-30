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

#ifndef MM_JITTERBUFFERCONFIG_H
#define MM_JITTERBUFFERCONFIG_H

/**
 * @brief A JitterBuffer's numbers, each with its default and its bounds, applied by clamped().
 *
 * A plain holder: whoever reads the numbers (a plugin's settings group)
 * fills one and calls clamped(), so a value out of range never reaches the
 * buffer.
 */
struct JitterBufferConfig
{
  /** @brief The bounds every delay of the buffer (min, initial, max) is clamped to. */
  static constexpr int c_lowestDelayMsecs = 20;
  static constexpr int c_highestDelayMsecs = 500;

  /** @brief One frame's duration: what one pull() plays. */
  int frameMsecs = 20;

  /** @brief The lowest target delay. */
  int minMsecs = 40;

  /** @brief The target delay before anything is measured. */
  int initialMsecs = 60;

  /** @brief The highest target delay. */
  int maxMsecs = 200;

  /** @brief How many arrivals the delay statistics look back on: 250 frames, 5 s at 20 ms. */
  int windowFrames = 250;

  /** @brief How much a lower target is let down at a time... */
  int lowerStepMsecs = 10;

  /** @brief ...and how often; also how long the buffer stays a frame off target before it is trimmed or stretched by one. */
  int lowerAfterMsecs = 2000;

  /** @brief An excess over the target counted as a burst... */
  int dropAboveMsecs = 60;

  /** @brief ...when it lasts this long: then one frame per period is dropped until the buffer is back at target. */
  int dropAfterMsecs = 1000;

  /** @brief Frames concealed in a row once the buffer runs dry, before it falls silent and starts again. */
  int maxConcealFrames = 5;

  /** @brief The most frames ever held; the oldest goes first. */
  int maxFrames = 50;

  /** @brief A change of the transit delay between two arrivals this large is the sender's clock jumping, not the network: the statistics start again. */
  int clockJumpMsecs = 1000;

  /** @brief This config with every number inside its bounds, and min <= initial <= max. */
  [[nodiscard]] JitterBufferConfig clamped() const noexcept;
};

#endif // MM_JITTERBUFFERCONFIG_H
