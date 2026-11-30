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

#ifndef MM_WIRESTRING_H
#define MM_WIRESTRING_H

#include <QString>

class QDataStream;
class QHostAddress;

/**
 * @namespace WireString
 * @brief A short text or an address on the wire: UTF-8 after a length of our own, never QDataStream's UTF-16.
 *
 * **The one place a payload's identifiers and names are encoded.**
 * QDataStream's own QString costs four bytes of length and two bytes a
 * character; an identifier (a version, a system's name, a MIME type, a
 * plugin id, a colour, a host) is short and Latin, so it goes as UTF-8
 * after one length byte (writeId()), and a name (a person's, a group's, a
 * file's) as UTF-8 after two (writeName()). Free text a person writes uses
 * WireText instead, the shorter of UTF-8 and UTF-16.
 *
 * **A writer never overflows its length**: a text longer than its field
 * holds is cut at a character boundary and logged -- a bug of the caller,
 * never a frame the reader cannot parse. **A reader never refuses on
 * content**: malformed UTF-8 reads as U+FFFD, as WireText; only a
 * truncated stream sets the stream's status (ReadPastEnd), which the
 * payload's own fromByteArray() checks.
 */
namespace WireString
{

/** @brief The most UTF-8 bytes writeId() sends: what one length byte holds. */
constexpr qsizetype c_maxIdBytes = 255;
/** @brief The most UTF-8 bytes writeName() sends: what two length bytes hold. */
constexpr qsizetype c_maxNameBytes = 65535;

/** @brief Writes text as a quint8 length and its UTF-8 bytes, cut at c_maxIdBytes. */
void writeId( QDataStream& stream, const QString& text );
/** @brief Reads what writeId() wrote; empty and the stream's status set on a truncated field. */
[[nodiscard]] QString readId( QDataStream& stream );

/** @brief Writes text as a quint16 length and its UTF-8 bytes, cut at c_maxNameBytes. */
void writeName( QDataStream& stream, const QString& text );
/** @brief Reads what writeName() wrote; empty and the stream's status set on a truncated field. */
[[nodiscard]] QString readName( QDataStream& stream );

/**
 * @brief Writes address as a protocol byte (0 none, 4, 6) and its 4 or 16 bytes, an IPv6 then its scope as writeId().
 *
 * **Deliberately not QHostAddress's own operator<<**, which writes an
 * IPv6 scope as QDataStream's UTF-16 QString; an IPv4 costs the same five
 * bytes. **A protocol a later version adds** (a byte above 6) is followed
 * by a length byte and its bytes: this reader skips it whole, reads a null
 * address and goes on with the next field.
 */
void writeAddress( QDataStream& stream, const QHostAddress& address );
/** @brief Reads what writeAddress() wrote: a null address for "none" or for a protocol this build does not know (the stream fine), and on a truncated field (the stream's status set). */
[[nodiscard]] QHostAddress readAddress( QDataStream& stream );

} // namespace WireString

#endif // MM_WIRESTRING_H
