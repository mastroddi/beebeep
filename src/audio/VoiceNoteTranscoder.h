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

#ifndef MM_VOICENOTETRANSCODER_H
#define MM_VOICENOTETRANSCODER_H

#include <QByteArray>
#include <QString>

#include <functional>
#include <span>

/**
 * @class VoiceNoteTranscoder
 * @brief Turns an Ogg/Opus voice note into a WAV, mono 16-bit at a lower rate, what a BeeBEEP 5.x can play everywhere -- and a 5.x's WAV into Ogg/Opus.
 *
 * **From the Opus decode, never a second recording**: the 5.x listener
 * hears exactly what a 6.x listener hears, and nothing about the recording
 * has to know who it will be sent to. 16 kHz keeps the whole band a voice
 * note at 24 kbit/s carries (Opus wideband reaches 8 kHz) at 32 KB a second,
 * about 3.8 MB for the longest note.
 *
 * **The same note always gives the same WAV, byte for byte**: nothing in
 * the decode, the resampler or the 16-bit rounding is random (no dither),
 * so a WAV whose size and SHA-256 were promised once can be made again
 * later instead of being kept.
 */
class VoiceNoteTranscoder
{
public:
  /** @brief The rate a WAV for a 5.x peer is written at. */
  static constexpr int c_legacyWavSampleRate = 16000;

  /**
   * @brief The longest WAV wavToOggOpus() takes, in seconds: the most a BeeBEEP 5.x lets a person set for a voice note.
   *
   * **Deliberately a security limit, not a setting**: a 5.x's note is
   * accepted without a click, and its WAV, up to 64 MiB, may hold hours of
   * 8 kHz samples. Read from the header, before any sample is decoded.
   */
  static constexpr int c_maxLegacyVoiceSeconds = 900;

  /** @brief How many decoded samples past its last granule position a note may hold: two of Opus's longest frames, 120 ms each, of end padding. */
  static constexpr qint64 c_endPaddingSamples = 2 * 5760;

  /**
   * @brief Decodes ogg_bytes and returns the WAV, all in memory: neither the note nor the WAV is ever a file.
   * @param ogg_bytes The voice note, Ogg/Opus, whole.
   * @param sample_rate The WAV's rate in Hz; the decoded 48 kHz is resampled to it.
   * @param error_string Set to why it failed, when it fails.
   * @return The 16-bit mono WAV; empty if the bytes are not Ogg/Opus or do not decode, if the note plays longer than
   *         c_maxLegacyVoiceSeconds, or if it holds more than its last granule position says.
   *
   * **A packet at a time**: decoded, resampled and written as the pages
   * are walked, never whole in memory as samples; the bytes are the same
   * as from one whole decode (the 5.x's offer promises their SHA-256).
   */
  [[nodiscard]] static QByteArray oggOpusToWav( const QByteArray& ogg_bytes, int sample_rate = c_legacyWavSampleRate, QString* error_string = nullptr );

  /**
   * @brief Whether ogg_bytes plays longer than c_maxLegacyVoiceSeconds, from its last granule position: nothing decoded.
   *
   * Such a note goes to a 5.x as an ordinary file, never as a voice note.
   * False for a note that says no length: oggOpusToWav() bounds that one as it decodes.
   */
  [[nodiscard]] static bool isLongerThanALegacyNote( const QByteArray& ogg_bytes );

  /** @brief Called with the decoded mono samples of a WAV, at its own rate, before they are encoded. */
  using SampleObserver = std::function<void( std::span<const float> mono_samples, int sample_rate )>;

  /**
   * @brief Encodes a WAV as an Ogg/Opus voice note at 48 kHz mono, at the encoder's default rate, all in memory.
   *
   * **The encoder's default bit rate, never the send-time choice**: a
   * converted note is a note kept, not one being sent over a given link.
   * @param wav_bytes The WAV, whole (WavReader's formats).
   * @param on_samples Optional: sees the decoded samples (a waveform is built from them).
   * @param error_string Set to why it failed, when it fails.
   * @return The Ogg/Opus note; empty if the bytes are not a WAV WavReader takes, hold no sample, or do not encode.
   */
  [[nodiscard]] static QByteArray wavToOggOpus( const QByteArray& wav_bytes, const SampleObserver& on_samples = {}, QString* error_string = nullptr );
};

#endif // MM_VOICENOTETRANSCODER_H
