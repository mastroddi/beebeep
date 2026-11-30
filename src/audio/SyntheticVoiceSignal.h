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

#ifndef MM_SYNTHETICVOICESIGNAL_H
#define MM_SYNTHETICVOICESIGNAL_H

#include <QList>
#include <QtGlobal>

#include <random>
#include <span>
#include <vector>

/**
 * @class SyntheticVoiceSignal
 * @brief The signal a synthetic microphone hears: low pink noise and, at a fixed interval, a ChirpMark -- each mark's first sample recorded.
 *
 * Pure and deterministic for a seed: generate() continues the stream
 * chunk after chunk, at 48 kHz mono. The first mark starts half an interval
 * in, so a pipeline has settled before it is measured.
 */
class SyntheticVoiceSignal
{
public:
  /** @brief The marks' interval by default: one every two seconds. */
  static constexpr int c_defaultMarkIntervalMsecs = 2000;

  /** @brief The background's level by default: pink noise far below the marks. */
  static constexpr float c_defaultNoiseDbfs = -50.0f;

  /** @brief The marks' peak level by default. */
  static constexpr float c_defaultMarkDbfs = -12.0f;

  explicit SyntheticVoiceSignal( int mark_interval_msecs = c_defaultMarkIntervalMsecs, float noise_dbfs = c_defaultNoiseDbfs,
                                 float mark_dbfs = c_defaultMarkDbfs, quint32 seed = 1975 );

  /**
   * @brief From now on the background also talks: the same pink noise in a voice's rhythm at talk_dbfs (peak); at or below -120 it stops.
   *
   * Bursts of 120-400 ms at 30-100 % of the level, pauses of 80-300 ms,
   * from a random stream of their own: the marks and the background stay
   * the same samples whether it talks or not. **What an echo canceller and
   * a noise suppressor need to see**: the suppressor takes away whatever
   * stays the same, and a canceller that hears the far end only in 30 ms
   * marks never learns the room -- nor that there is none, with headphones
   * -- and holds back the near end's voice whenever the far end's plays.
   */
  void setTalk( float talk_dbfs );

  /**
   * @brief The voice talks only in its turns, as two people do: turns of turn_msecs, this voice's the first (turn 1) or the second (turn 2) of
   *        each pair, and on overlap_msecs into the other's; turn 0 talks all the time (the default).
   *
   * The turns are counted on a clock both ends share -- position_zero_frame is where this stream's first sample falls on it, in samples --
   * so two voices given turns 1 and 2 alternate whatever moment each started. Only the talking follows the turns: the marks and the quiet
   * background go on, the instrument's. **Why**: an echo canceller converges while the far end talks alone; two voices that never pause
   * hold it in double talk for the whole call, which a person never does.
   */
  void setTurns( int turn, int turn_msecs, int overlap_msecs, qint64 position_zero_frame );

  /** @brief Fills out with the stream's next samples. */
  void generate( std::span<float> out );

  /** @brief The index (in samples from the stream's start) of every mark started so far. */
  [[nodiscard]] const QList<qint64>& markStartFrames() const noexcept { return m_markStarts; }

  /** @brief Samples generated so far. */
  [[nodiscard]] qint64 generatedFrames() const noexcept { return m_position; }

  /** @brief The marks' interval in samples. */
  [[nodiscard]] qint64 markIntervalFrames() const noexcept { return m_markInterval; }

private:
  [[nodiscard]] float nextPinkNoise();
  [[nodiscard]] bool isMyTurn() const noexcept;

  qint64 m_markInterval;
  float m_noiseAmplitude;
  std::vector<float> m_mark;
  std::mt19937 m_random;
  std::uniform_real_distribution<float> m_white;
  float m_pink[7] = {};
  float m_talkAmplitude = 0.0f;
  std::minstd_rand m_talkRandom;
  qint64 m_talkLeft = 0;
  bool m_talking = false;
  float m_talkLevel = 0.0f;
  int m_turn = 0;
  qint64 m_turnFrames = 0;
  qint64 m_overlapFrames = 0;
  qint64 m_positionZeroFrame = 0;
  qint64 m_position = 0;
  qint64 m_nextMark;
  QList<qint64> m_markStarts;
};

#endif // MM_SYNTHETICVOICESIGNAL_H
