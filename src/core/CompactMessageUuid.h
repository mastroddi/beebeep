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


#ifndef MM_COMPACTMESSAGEUUID_H
#define MM_COMPACTMESSAGEUUID_H

#include <QByteArray>
#include <QUuid>

class CompactPairKeys;

/**
 * @namespace CompactMessageUuid
 * @brief The QUuid a private compact message is stored under, derived from its 4-byte id and the pair's keys.
 *
 * A narrow link carries a private message's 4-byte id
 * (CompactMessageIdCounter), not the database's QUuid; both ends derive
 * the same QUuid from it: HMAC-SHA256( K_uuid, sender's identity key ||
 * recipient's || id, 4 bytes big-endian ), UUID version 8, version and
 * variant bits set over the first 16 bytes. Only the two ends hold K_uuid,
 * so nobody else can tell the uuid of a message before it arrives --
 * **deliberately not the public signing key**: from one uuid seen, a third
 * person could find the id by trying the 2^32 values, then name the
 * sender's next messages first and have the real ones taken for copies. A
 * beep, which anyone may read, carries its random uuid itself
 * (CompactBeepPayload) for the same reason.
 *
 * **Deliberately its own file, not the counter's**: the counter numbers
 * this installation's messages, this names any sender's.
 */
namespace CompactMessageUuid
{

/** @brief The QUuid of a private message this side sends to the pair's peer; null for invalid keys. */
[[nodiscard]] QUuid fromLocal( const CompactPairKeys& keys, quint32 message_id );

/** @brief The QUuid of a private message the pair's peer sent to this side; null for invalid keys. */
[[nodiscard]] QUuid fromPeer( const CompactPairKeys& keys, quint32 message_id );

} // namespace CompactMessageUuid

#endif // MM_COMPACTMESSAGEUUID_H
