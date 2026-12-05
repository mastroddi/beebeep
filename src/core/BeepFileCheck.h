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

#ifndef MM_BEEPFILECHECK_H
#define MM_BEEPFILECHECK_H

#include <QByteArray>
#include <QString>

/**
 * @class BeepFileCheck
 * @brief Whether a file is a sound BeeBEEP can play as its beep: a WAV of up to c_longestSecs seconds and c_largestBytes.
 *
 * **The header, read and not played**: RIFF/WAVE, a `fmt ` chunk of PCM or
 * float samples (or their WAVE_FORMAT_EXTENSIBLE form), 1 or 2 channels,
 * 8-32 bits, 8-192 kHz, a `data` chunk with samples -- what QSoundEffect
 * plays on every desktop. So the check needs no audio device and a test
 * runs it anywhere. A renamed MP3 or OGG, a truncated file, a long one are
 * refused before anything is copied.
 */
class BeepFileCheck
{
public:
  /** The longest sound taken as a beep. */
  static constexpr int c_longestSecs = 10;
  /** The largest file taken as a beep. */
  static constexpr qint64 c_largestBytes = 2 * 1024 * 1024;

  /**
   * @brief Whether bytes are a playable WAV within the limits.
   * @param bytes The whole file.
   * @param reason Set to why not, in English for the log; may be null.
   */
  [[nodiscard]] static bool isPlayableWav( const QByteArray& bytes, QString* reason = nullptr );

  /**
   * @brief Whether the file at file_path is a playable WAV within the limits; reads at most c_largestBytes + 1.
   * @param file_path The file.
   * @param reason Set to why not, in English for the log; may be null.
   */
  [[nodiscard]] static bool isPlayableWavFile( const QString& file_path, QString* reason = nullptr );

  /** @brief Whether bytes are BeeBEEP 5.x's own beep.wav, byte for byte (its SHA-256). */
  [[nodiscard]] static bool isBeeBeep5Beep( const QByteArray& bytes );
};

#endif // MM_BEEPFILECHECK_H
