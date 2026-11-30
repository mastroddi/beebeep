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

#ifndef MM_VOICEWAVEFORMBUILDER_H
#define MM_VOICEWAVEFORMBUILDER_H

#include <QByteArray>
#include <QList>

#include <span>

/**
 * @class VoiceWaveformBuilder
 * @brief Reduces a voice note's decoded mono samples to the few one-byte bar amplitudes a voice bubble draws.
 *
 * Pure arithmetic, no Qt Multimedia: VoiceWaveformExtractor feeds it
 * whatever QAudioDecoder produces, a unit test feeds it synthetic signals.
 *
 * **Fixed 20 ms loudness frames, grouped into bars only at build()**: the
 * total length isn't known while samples are still arriving (a decoder
 * reports its own duration late, or never), so each frame's RMS is kept
 * (6000 floats for the longest, two-minute note) and bars are the loudest
 * frame of each even slice of them. The loudest frame, not the mean: a
 * bar spanning a word and the pause after it should read as the word.
 *
 * **Decibels relative to the note's own loudest bar**: loudness is
 * logarithmic, so bars map a c_dynamicRangeDb window below the peak onto
 * 0-255 -- a quiet recording still fills the bubble, and a whisper next
 * to a shout stays visible instead of flattening to nothing. A note whose
 * peak never rises above c_silenceFloor (a muted microphone) stays all
 * zeros rather than having its hiss amplified into a fake voice.
 */
class VoiceWaveformBuilder
{
public:
  /** @brief How far below the note's own peak a frame still draws above zero. */
  static constexpr float c_dynamicRangeDb = 40.0f;

  /** @brief RMS below which the whole note counts as silence (about -80 dBFS). */
  static constexpr float c_silenceFloor = 1.0e-4f;

  /**
   * @param bar_count How many bars build() produces at most -- fewer only for a note shorter than bar_count frames.
   */
  explicit VoiceWaveformBuilder( int bar_count );

  /**
   * @brief Appends decoded samples, continuing the frame the previous call left half-filled.
   * @param mono_samples Samples normalized to [-1, 1], already mixed down to one channel.
   * @param sample_rate The samples' rate in Hz; a change mid-stream starts a fresh frame.
   */
  void addSamples( std::span<const float> mono_samples, int sample_rate );

  /**
   * @brief The bars accumulated so far: one byte each, 0 silent to 255 loudest.
   * @return Empty if no complete or partial frame was ever added.
   */
  [[nodiscard]] QByteArray build() const;

private:
  int m_barCount;
  int m_sampleRate = 0;
  QList<float> m_frameRms;
  double m_pendingSquareSum = 0.0;
  int m_pendingSampleCount = 0;

};

#endif // MM_VOICEWAVEFORMBUILDER_H
