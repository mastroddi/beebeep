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

#ifndef MM_AUDIOCODECDURATION_H
#define MM_AUDIOCODECDURATION_H

#include <QByteArray>

/**
 * @namespace AudioCodecDuration
 * @brief How long a received voice frame lasts, from its codec and its packet: the one place that knows it.
 *
 * **Opus says it in its packet** (the TOC: 2.5 to 120 ms, several frames
 * per packet included), so a sender may change its packet duration
 * mid-call and the receiver follows. **Any other codec is unknown here**:
 * a 6.0.0 never receives Codec2 (a sender sends a codec only to a peer
 * that lists it as a decoder), and its arithmetic comes with the build that
 * decodes it. Unknown means "as long as the stream's newest known frame".
 */
namespace AudioCodecDuration
{

/** @brief The shortest and the longest frame a receiver takes, in samples at 48 kHz: 2.5 ms and 120 ms, Opus's own bounds. */
inline constexpr int c_minSamples = 120;
inline constexpr int c_maxSamples = 5760;

/**
 * @brief The frame's duration in samples at 48 kHz.
 * @param codec_value The AudioMediaFrame prefix's codec, 0-7.
 * @param packet The codec's packet, untrusted.
 * @return c_minSamples to c_maxSamples, or 0 when unknown: another codec, an empty or damaged packet, a duration out of bounds.
 */
[[nodiscard]] int samplesOf( quint8 codec_value, const QByteArray& packet ) noexcept;

} // namespace AudioCodecDuration

#endif // MM_AUDIOCODECDURATION_H
