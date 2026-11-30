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

#ifndef MM_OPUSENCODERCONFIG_H
#define MM_OPUSENCODERCONFIG_H

/**
 * @brief What an OpusFrameEncoder is asked for: its numbers, each with its default and its bounds.
 *
 * A plain holder: whoever reads the numbers (a plugin's settings group,
 * BeeBEEP's own settings for the voice notes) fills one and calls
 * clamped(), so a value out of range never reaches libopus.
 */
struct OpusEncoderConfig
{
  static constexpr int c_minBitrateBps = 8000;
  static constexpr int c_maxBitrateBps = 64000;
  static constexpr int c_maxComplexity = 10;
  static constexpr int c_maxExpectedLossPercent = 30;

  /** @brief The target bit rate: every packet's size with vbr off, an average with it on. */
  int bitrateBps = 24000;

  /**
   * @brief Variable bit rate: each packet as long as its sound needs.
   *
   * **Deliberately off by default**: on a live link the size of each packet
   * would follow the speech, and packet sizes have let known phrases be
   * recognised through the encryption (RFC 6562). A constant size says
   * nothing; a file, sent whole, may take it on.
   */
  bool vbr = false;

  /** @brief One frame's duration: 10, 20, 40 or 60 ms (the longer two for a walkie-talkie's slower links). */
  int frameMsecs = 20;

  /** @brief The encoder's effort, 0 to 10. */
  int complexity = 9;

  /** @brief In-band forward error correction: each packet carries a coarse copy of the previous frame. */
  bool inbandFec = true;

  /** @brief The loss the encoder protects against, 0 to 30 %. */
  int expectedLossPercent = 5;

  /** @brief Discontinuous transmission: off by default, so silence keeps the far end's playout clock simple. */
  bool dtx = false;

  /** @brief This config with every number brought inside its bounds; a frame duration not allowed becomes the nearest allowed one. */
  [[nodiscard]] OpusEncoderConfig clamped() const noexcept;
};

#endif // MM_OPUSENCODERCONFIG_H
