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

#ifndef MM_FRAMECOMPRESSION_H
#define MM_FRAMECOMPRESSION_H

#include "FrameLimits.h"

#include <QByteArray>

#include <algorithm>

/**
 * @namespace FrameCompression
 * @brief Sealed bytes compressed only when it pays: one leading encoding byte, then the bytes raw or deflated.
 *
 * **Deliberately per frame, never per link**: deflate grows a frame of a
 * few dozen bytes and gains nothing on a photo or a voice note, so a frame
 * is deflated only from c_minCompressedBytes on, and the result kept only
 * when it is smaller. The byte travels inside the ciphertext, under its tag.
 *
 * **Deliberately raw deflate**, not qCompress()'s form: no stated size, no
 * zlib header, no Adler-32 -- 10 bytes a frame. The seal's GCM tag already
 * proves every byte; an unencrypted link has TCP's checksum, as for any of
 * its frames. The inflated size is bounded by FrameLimits::c_maxUncompressedBytes
 * while inflating (BoundedInflate).
 *
 * **An encoding this reader does not know refuses the bytes**: it is what
 * says what the bytes are, so a later one is sent only to a peer that reads it.
 */
namespace FrameCompression
{

/** @brief How the bytes after the leading byte are encoded. **On the wire**: explicit values, append-only. */
enum class FrameEncoding : quint8
{
  Raw = 0,     /**< The bytes as they are. */
  Deflate = 1, /**< A raw deflate stream (windowBits -15): no header, no checksum. */
  NumFrameEncodings
};

/** @brief The smallest input worth a deflate trial: below it the trial only costs. */
constexpr qsizetype c_minCompressedBytes = 64;

/**
 * @brief How many times its own size a Deflate body may inflate to, with c_inflateSlackBytes on top.
 *
 * **Deliberately a ratio, not only FrameLimits::c_maxUncompressedBytes**:
 * deflate reaches about 1000:1 on zeros, so a 16 KiB frame would cost a
 * 16 MiB allocation and its inflate on the network thread, frame after
 * frame. Bounded so, what a peer makes this node inflate grows with what it
 * sends. **On the wire**: pack() never deflates past it, so the reader of the
 * same version never refuses an honest frame -- honest text sits far below
 * it, and a frame that would pass it (a zero-filled file chunk) goes Raw.
 */
constexpr qint64 c_maxInflateRatio = 64;
/** @brief What any Deflate body may inflate to whatever its size: a small frame's honest ratio may pass c_maxInflateRatio. */
constexpr qint64 c_inflateSlackBytes = 4 * 1024;

/** @brief The most a Deflate body of deflated_size bytes may inflate to. */
[[nodiscard]] constexpr qint64 maxInflatedBytes( qint64 deflated_size ) noexcept
{
  return std::min( FrameLimits::c_maxUncompressedBytes, c_maxInflateRatio * deflated_size + c_inflateSlackBytes );
}

/**
 * @brief The encoding byte, then bytes deflated when that makes them smaller and they inflate back within maxInflatedBytes(), as they are otherwise.
 * @param bytes What is about to be sealed.
 * @param try_deflate False to skip the trial (a caller that knows the bytes do not shrink): Raw.
 * @param deflated Set to whether the bytes went Deflate; may be null.
 * @return One byte longer than bytes at most.
 */
[[nodiscard]] QByteArray pack( const QByteArray& bytes, bool try_deflate = true, bool* deflated = nullptr );

/**
 * @brief The bytes pack() was given.
 * @param packed A peer's bytes, already opened.
 * @param ok Set to false for an empty input, an encoding this reader does not know, a stream past maxInflatedBytes() of its own size or one that does not inflate; must not be null.
 * @return The bytes; empty when *ok is false.
 */
[[nodiscard]] QByteArray unpack( const QByteArray& packed, bool* ok );

} // namespace FrameCompression

#endif // MM_FRAMECOMPRESSION_H
