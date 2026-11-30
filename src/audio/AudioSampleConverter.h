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

#ifndef MM_AUDIOSAMPLECONVERTER_H
#define MM_AUDIOSAMPLECONVERTER_H

#include <QAudioFormat>

#include <span>
#include <vector>

/**
 * @class AudioSampleConverter
 * @brief Converts between a device's interleaved samples (any QAudioFormat) and the pipeline's mono floats, at the device's rate.
 *
 * To mono: the channels are averaged. From mono: the sample is written to
 * every channel. The rate is not this class's business (AudioResampler).
 */
class AudioSampleConverter
{
public:
  /** @brief Appends the mono floats of bytes (whole frames only; a trailing partial frame is ignored). */
  static void toMonoFloat( const char* bytes, qsizetype byte_count, const QAudioFormat& format, std::vector<float>& output );

  /** @brief Writes samples into out as interleaved frames of format; out holds samples.size() * format.bytesPerFrame() bytes. */
  static void fromMonoFloat( std::span<const float> samples, const QAudioFormat& format, char* out );
};

#endif // MM_AUDIOSAMPLECONVERTER_H
