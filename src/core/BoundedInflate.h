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

#ifndef MM_BOUNDEDINFLATE_H
#define MM_BOUNDEDINFLATE_H

#include <QByteArray>
#include <QString>
#include <QtGlobal>

/**
 * @namespace BoundedInflate
 * @brief qCompress()'s output inflated, stopping at the first byte over a bound: **the one place this build inflates bytes it did not make**.
 *
 * **Deliberately not qUncompress()**: Qt takes the 4-byte size at the
 * front as a hint only and grows its buffer past it until the stream ends
 * or memory does, so a few kilobytes claiming a small size can inflate to
 * gigabytes. Here zlib's inflate() runs over the stream in chunks into a
 * buffer that never grows past max_bytes; the stated size only sizes the
 * first allocation, and only when within the bound.
 *
 * Plain Qt and zlib, no BeeBEEP class: a plugin that links Qt only builds
 * this same file into itself.
 *
 * **Deliberately no name of a zlib function** (inflate, zlibVersion...): a
 * zlib built with Z_PREFIX, as the one Qt carries, makes each a macro, which
 * would rename the definition here and not the callers that never include
 * zlib.h.
 */
namespace BoundedInflate
{

/**
 * @brief The bytes qCompress() deflated, or nothing when they inflate past max_bytes or do not inflate.
 * @param compressed qCompress()'s output: a 4-byte big-endian size, then a zlib stream.
 * @param max_bytes The most this may inflate to.
 * @param ok Set to true only for a whole stream within max_bytes; must not be null.
 * @return The inflated bytes; empty when *ok is false.
 */
[[nodiscard]] QByteArray inflateQCompressed( const QByteArray& compressed, qint64 max_bytes, bool* ok );

/**
 * @brief A raw deflate stream (no zlib header, no checksum) inflated, or nothing when it inflates past max_bytes or does not inflate.
 * @param deflated deflate()'s output with windowBits -15.
 * @param max_bytes The most this may inflate to.
 * @param ok Set to true only for a whole stream within max_bytes; must not be null.
 * @return The inflated bytes; empty when *ok is false.
 */
[[nodiscard]] QByteArray inflateRaw( const QByteArray& deflated, qint64 max_bytes, bool* ok );

/** @brief The zlib this build inflates with, as the library says at run time (e.g. "1.3.2"): the system's, or Qt's own on Windows. */
[[nodiscard]] QString zlibRuntimeVersion();

} // namespace BoundedInflate

#endif // MM_BOUNDEDINFLATE_H
