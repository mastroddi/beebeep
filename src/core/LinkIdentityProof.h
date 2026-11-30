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


#ifndef MM_LINKIDENTITYPROOF_H
#define MM_LINKIDENTITYPROOF_H

#include <QByteArray>
#include <QUuid>

/**
 * @namespace LinkIdentityProof
 * @brief The data of a Message::Type::Identity: the sender's uuid, and a tag proving it came from the end that holds this link's keys.
 *
 * data = uuid (16 bytes, RFC 4122) || tag (32 bytes), tag =
 * HMAC-SHA256( link confirmation key, uuid || role byte || link id as 8
 * big-endian bytes ). The key comes out of the handshake
 * (ConnectionSocketKeyExchange::linkConfirmationKey()), which mixed both
 * ends' static keys: only the holder of the static key announced in the
 * Hello can make a tag the other end accepts, so the uuid is bound to
 * that key. The role byte keeps the two directions of one link from ever
 * sharing a tag (a reflected proof fails); the link id is 0 on Bluetooth,
 * which has none -- the key is already unique per link.
 *
 * **Only grows**: a later build may append fields after the tag;
 * verify() reads the first c_proofSize bytes and ignores the rest, like
 * every payload here. The tag covers only what it names.
 *
 * **Explicit, not "the first GCM frame proves it"**: a link negotiated
 * unencrypted (policy Forbidden/Optional) has no GCM frame, and the uuid
 * must be proven there too.
 */
namespace LinkIdentityProof
{

/** @brief The sender's end of the link, as the role byte carries it -- part of the wire format. */
enum class SenderRole : quint8
{
  Dialer = 0,
  Acceptor = 1,
  NumSenderRoles
};

/** @brief The length of an Identity's data: 16 bytes of uuid, 32 of tag. */
inline constexpr int c_proofSize = 16 + 32;

/**
 * @brief Builds this side's Identity data.
 * @param local_uuid This installation's private uuid.
 * @param link_confirmation_key The link's ConnectionSocketKeyExchange::linkConfirmationKey().
 * @param sender_role This side's role on the link.
 * @param link_id The link id (0 on Bluetooth).
 * @return c_proofSize bytes, or an empty array if the key is empty.
 */
[[nodiscard]] QByteArray pack( const QUuid& local_uuid, const QByteArray& link_confirmation_key, SenderRole sender_role, quint64 link_id );

/**
 * @brief Checks a peer's Identity data and extracts its uuid.
 *
 * **A bad proof is routine data, not an error**: no log line here, the
 * caller knows which peer sent it.
 *
 * @param data The received Identity's data.
 * @param link_confirmation_key The link's ConnectionSocketKeyExchange::linkConfirmationKey().
 * @param sender_role The peer's role on the link (the opposite of this side's).
 * @param link_id The link id (0 on Bluetooth).
 * @param out_uuid Filled with the peer's uuid when the proof holds; left untouched otherwise.
 * @return True only for at least c_proofSize bytes (the rest ignored), a non-null uuid and a tag that verifies.
 */
[[nodiscard]] bool verify( const QByteArray& data, const QByteArray& link_confirmation_key, SenderRole sender_role, quint64 link_id, QUuid& out_uuid );

} // namespace LinkIdentityProof

#endif // MM_LINKIDENTITYPROOF_H
