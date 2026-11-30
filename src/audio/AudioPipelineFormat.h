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

#ifndef MM_AUDIOPIPELINEFORMAT_H
#define MM_AUDIOPIPELINEFORMAT_H

#include <QtGlobal>

/**
 * @namespace AudioPipelineFormat
 * @brief The one sample format inside every audio pipeline: 48 kHz, mono, 32-bit float in [-1, 1].
 *
 * **Deliberately one format everywhere**: 48 kHz is Opus's native rate, a
 * rate the echo canceller takes and the rate most devices run at; mono is
 * what a voice needs. A device that offers something else is converted at
 * its adapter (QtAudioCaptureBackend, QtAudioPlaybackBackend), so nothing
 * between the two ever asks which format it holds.
 */
namespace AudioPipelineFormat
{

/** @brief Samples per second. */
constexpr int c_sampleRate = 48000;

/** @brief Always one: a voice. */
constexpr int c_channelCount = 1;

/** @brief Samples in one millisecond. */
constexpr int c_framesPerMsec = c_sampleRate / 1000;

/** @brief The chunk the processor works in: 10 ms, its own requirement. */
constexpr int c_chunkMsecs = 10;

/** @brief Samples in one processor chunk. */
constexpr int c_chunkFrames = c_chunkMsecs * c_framesPerMsec;

/** @brief Samples in msecs milliseconds. */
[[nodiscard]] constexpr int framesFor( int msecs ) noexcept { return msecs * c_framesPerMsec; }

/** @brief Milliseconds that frame_count samples last, fractional. */
[[nodiscard]] constexpr double msecsOf( qint64 frame_count ) noexcept { return static_cast<double>( frame_count ) / c_framesPerMsec; }

} // namespace AudioPipelineFormat

#endif // MM_AUDIOPIPELINEFORMAT_H
