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


#ifndef MM_SIGNEDPAYLOADLAYOUT_H
#define MM_SIGNEDPAYLOADLAYOUT_H

#include <QByteArray>
#include <QtGlobal>

class QDataStream;

/**
 * @namespace SignedPayloadLayout
 * @brief The layout of a payload signed by its sender: format version, signature, then the fields.
 *
 * AnnouncePayload and ByePayload use it, and the beep payload, not built
 * yet, will. The signature covers the format version byte and **every
 * byte after the signature**, to the end of the payload.
 *
 * **Deliberately second, not last**: "the signature over everything before
 * it" and "fields only grow, appended at the end, trailing bytes ignored"
 * cannot both hold -- a field appended after a trailing signature would be
 * unsigned, and one appended before it would move the signature where an
 * older reader cannot find it. Here an older reader verifies over all the
 * trailing bytes, so a newer sender's extra fields are covered too, and
 * then reads the fields it knows.
 */
namespace SignedPayloadLayout
{

/** @brief The bytes a signature covers: format_version || fields. */
[[nodiscard]] QByteArray signedBytes( quint8 format_version, const QByteArray& fields );

/** @brief The payload on the wire: format_version (quint8), signature (QByteArray), then fields as they are. */
[[nodiscard]] QByteArray assemble( quint8 format_version, const QByteArray& signature, const QByteArray& fields );

/**
 * @brief Splits a payload built by assemble().
 * @param bytes The payload (untrusted).
 * @param format_version Set to the leading format-version byte.
 * @param signature Set to the signature.
 * @param fields Set to every byte after the signature, unknown trailing fields included.
 * @return False only for a stream truncated before the end of the signature; the out parameters are then untouched.
 */
[[nodiscard]] bool split( const QByteArray& bytes, quint8& format_version, QByteArray& signature, QByteArray& fields );

/**
 * @brief True when the length prefix of the next QByteArray or QString in stream fits in what is left of it.
 *
 * **Checked before every variable-length field of a datagram**: these bytes
 * arrive unauthenticated over UDP, and Qt's operator>> sizes its buffer
 * from the prefix before it finds the data missing -- an 80-byte datagram
 * claiming a 2 GB name would cost a 1 MiB allocation each. A null prefix
 * (0xFFFFFFFF) fits: it reads as a null value and allocates nothing.
 */
[[nodiscard]] bool nextLengthFits( QDataStream& stream );

} // namespace SignedPayloadLayout

#endif // MM_SIGNEDPAYLOADLAYOUT_H
