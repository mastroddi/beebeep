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

#ifndef MM_PINGPONG_H
#define MM_PINGPONG_H

#include <QByteArray>
#include <QtGlobal>

/**
 * @namespace PingPong
 * @brief The keepalive's two tiny fixed-shape payloads: a Ping's token, and a Pong's token plus the responder's interval.
 *
 * A free pack/unpack pair per message, not a Payload class (the project's
 * rule for a small control message); big-endian, like every payload.
 * Its own file so the two shapes can be tested on their own.
 */
namespace PingPong
{

/** @brief Packs a Ping token: 4 bytes. */
[[nodiscard]] QByteArray packPingToken( quint32 token );

/** @brief Unpacks a Ping token from the first four bytes, ignoring a later build's trailer; false only for a payload shorter than one. */
[[nodiscard]] bool unpackPingToken( const QByteArray& payload, quint32& token );

/**
 * @brief Packs a Pong: the Ping's token, then the responder's own keepalive interval in milliseconds.
 *
 * **Appended and optional**: the token keeps its place, so the interval is
 * only a trailer. A build without it sends 4 bytes (read as "no hint").
 * Anything after the interval is a later build's trailer, ignored.
 */
[[nodiscard]] QByteArray packPong( quint32 token, quint32 interval_msecs );

/**
 * @brief Unpacks a Pong: the token and the responder's interval.
 * @param payload The Pong's data.
 * @param token Set from the first four bytes.
 * @param interval_msecs Set from the four bytes after the token, whatever follows them; 0 is "no hint".
 * @return False when the token or the interval is missing: a truncated Pong.
 */
[[nodiscard]] bool unpackPong( const QByteArray& payload, quint32& token, quint32& interval_msecs );

} // namespace PingPong

#endif // MM_PINGPONG_H
