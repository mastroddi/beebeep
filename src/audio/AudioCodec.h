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

#ifndef MM_AUDIOCODEC_H
#define MM_AUDIOCODEC_H

#include <QtGlobal>

/**
 * @brief The codec of a voice frame, 3 bits of AudioMediaFrame's prefix.
 *
 * Explicit values, append-only, at most 7: a value is a wire fact. **Only
 * Opus is decoded today**; Codec2's three modes are reserved for an
 * emergency mode, so that a later build may send them to a peer that says
 * it decodes them, and this build conceals them instead of misreading them.
 */
enum class AudioCodec : quint8
{
  Opus = 0,
  Codec2Mode3200 = 1, /**< Reserved, not decoded. */
  Codec2Mode1200 = 2, /**< Reserved, not decoded. */
  Codec2Mode700C = 3, /**< Reserved, not decoded. */
  NumAudioCodecs
};

#endif // MM_AUDIOCODEC_H
