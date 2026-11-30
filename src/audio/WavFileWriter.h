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

#ifndef MM_WAVFILEWRITER_H
#define MM_WAVFILEWRITER_H

#include <QString>

#include <span>

class QIODevice;

/**
 * @class WavFileWriter
 * @brief Writes mono 16-bit PCM samples into a RIFF/WAVE stream on a device: the voice note a BeeBEEP 5.x reads.
 *
 * The header is written first with zero sizes, and finish() goes back to
 * fill them in -- so the device must be seekable (a file, a buffer).
 */
class WavFileWriter
{
public:
  /**
   * @param device Open for writing, seekable; not owned, outlives the writer.
   * @param sample_rate The samples' rate in Hz.
   */
  WavFileWriter( QIODevice* device, int sample_rate );

  /** @brief Writes the 44-byte header; false if the device refuses it. */
  [[nodiscard]] bool writeHeader();

  /** @brief Appends samples in [-1, 1], clamped and rounded to 16 bits. */
  [[nodiscard]] bool writeSamples( std::span<const float> samples );

  /** @brief Fills in the header's two sizes; false if the device cannot seek or write. */
  [[nodiscard]] bool finish();

  [[nodiscard]] qint64 samplesWritten() const noexcept { return m_samplesWritten; }
  [[nodiscard]] const QString& errorString() const noexcept { return m_errorString; }

  /** @brief The 44-byte canonical header of a mono 16-bit stream of sample_count samples. */
  [[nodiscard]] static QByteArray header( int sample_rate, qint64 sample_count );

private:
  QIODevice* mp_device;
  int m_sampleRate;
  qint64 m_samplesWritten = 0;
  QString m_errorString;
};

#endif // MM_WAVFILEWRITER_H
