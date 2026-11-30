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

#ifndef MM_LINKRETIREPROTOCOL_H
#define MM_LINKRETIREPROTOCOL_H

#include <QByteArray>
#include <QtGlobal>

/**
 * @namespace LinkRetireProtocol
 * @brief The payload shared by Message::Type::LinkRetire and LinkRetireAck: the link id both ends learned from the Hello exchange.
 *
 * **A free pack/unpack pair, not a Payload class**: a fixed-shape control
 * message with one field, like NetworkDiscoveryProtocol's announcement.
 * Both messages travel on the very link they name, so the id is a check
 * that the two ends mean the same connection, not a lookup key.
 */
namespace LinkRetireProtocol
{

/** @brief Packs link_id, big-endian, ready to wrap in a LinkRetire or LinkRetireAck Message. */
[[nodiscard]] QByteArray packLinkId( quint64 link_id );

/**
 * @brief Unpacks the link id of a LinkRetire or LinkRetireAck payload.
 * @param payload The Message's data().
 * @param link_id Set on success; left untouched otherwise.
 * @return True for a well-formed, non-zero id. Trailing bytes are ignored, so a later build may append fields.
 */
[[nodiscard]] bool unpackLinkId( const QByteArray& payload, quint64& link_id );

} // namespace LinkRetireProtocol

#endif // MM_LINKRETIREPROTOCOL_H
