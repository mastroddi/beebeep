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

#include <QByteArray>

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
 * @brief The encoding byte, then bytes deflated when that makes them smaller, as they are otherwise.
 * @param bytes What is about to be sealed.
 * @param try_deflate False to skip the trial (a caller that knows the bytes do not shrink): Raw.
 * @param deflated Set to whether the bytes went Deflate; may be null.
 * @return One byte longer than bytes at most.
 */
[[nodiscard]] QByteArray pack( const QByteArray& bytes, bool try_deflate = true, bool* deflated = nullptr );

/**
 * @brief The bytes pack() was given.
 * @param packed A peer's bytes, already opened.
 * @param ok Set to false for an empty input, an encoding this reader does not know, a stream past the bound or one that does not inflate; must not be null.
 * @return The bytes; empty when *ok is false.
 */
[[nodiscard]] QByteArray unpack( const QByteArray& packed, bool* ok );

} // namespace FrameCompression

#endif // MM_FRAMECOMPRESSION_H
