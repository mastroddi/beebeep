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

#ifndef MM_NETWORKDISCOVERYPROTOCOL_H
#define MM_NETWORKDISCOVERYPROTOCOL_H

#include "DiscoveryDatagramKind.h"
#include "DiscoveryDatagramRefusal.h"

#include <QByteArray>
#include <QtGlobal>

class DiscoveryDatagramKey;

/**
 * @namespace NetworkDiscoveryProtocol
 * @brief The one wire format shared by every UDP peer-discovery mechanism -- NetworkBroadcaster (subnet broadcast) and NetworkMulticaster (opt-in multicast group).
 *
 * Both carry the same signed datagrams; only their distribution
 * mechanism differs (subnet broadcast vs. a joined multicast group). One
 * shared set of free functions, so the wire format itself (magic,
 * version, form, byte order) can never drift between the two -- see
 * c_magic's own comment on why it must never change regardless of which
 * class sends or receives it.
 */
namespace NetworkDiscoveryProtocol
{

/**
 * Deliberately binary rather than a printable string, unlike the old
 * "BEE-BEEP" style textual header: it must be unambiguous at a glance (and
 * in a hex dump) that this is a different, incompatible protocol, not an
 * extension of the old one. Never reuse this value for anything else, and
 * never change it even across future c_protocolVersion bumps -- it is the
 * one constant a hypothetical old-BeeBEEP compatibility patch (or any
 * future BeeBEEP generation) could key off forever to recognize "this is a
 * BeeBEEP peer, just possibly one I can't otherwise understand".
 */
constexpr quint64 c_magic = 0xBEEBEEBEEBEEBEEBULL;

/**
 * The framing of the signed datagrams: magic, this version, a form
 * byte, then the kind and the payload -- in clear (Open) or sealed
 * under the network password (Sealed). **It names the header's shape
 * only**: a new kind or a new payload field never bumps it. Also
 * Bonjour's TXT `bv`. **Version 1**, the "dial me" datagram of magic
 * and TCP port alone, is neither sent nor read: no build outside a
 * development LAN ever spoke it, and a datagram with no identity has no
 * place in a lease.
 */
constexpr quint8 c_protocolVersion = 2;

/**
 * The largest datagram one send may be: IPv6's minimum MTU (1280) less its
 * header (40) and UDP's (8), so it is never fragmented on any path,
 * multicast included. The largest Announce, sealed, is 744 bytes.
 */
constexpr int c_maxDatagramBytes = 1232;

/**
 * @brief Whether datagram starts with c_magic -- what a transport hands on to PresenceAnnouncer, whatever its version or form.
 *
 * Anything else is not ours (with the legacy bridge, maybe an old 5.x one).
 */
[[nodiscard]] bool hasMagic( const QByteArray& datagram ) noexcept;

/**
 * @brief Frames one signed payload (AnnouncePayload, ByePayload) as a version-2 datagram.
 * @param kind Which payload it is.
 * @param payload The signed payload's bytes.
 * @param key Valid: the kind and the payload are sealed under it (the Sealed form). Invalid: they go in clear (the Open form).
 * @return The datagram; empty if sealing failed or it would exceed c_maxDatagramBytes (a sender that did not clean its name through TextRules), never a fragmented one.
 */
[[nodiscard]] QByteArray packDatagram( DiscoveryDatagramKind kind, const QByteArray& payload, const DiscoveryDatagramKey& key );

/**
 * @brief Unframes a version-2 datagram.
 *
 * **The form must match the key**: a node with a network password drops
 * every Open datagram and a node without one every Sealed datagram -- the
 * Hello's own rule, and what keeps two groups under different passwords
 * apart. Silent: whatever arrives on a discovery port is untrusted, and the
 * caller counts, never logs above debug.
 *
 * @param datagram The bytes received on a discovery port (untrusted).
 * @param key This node's key: valid under a network password, invalid without.
 * @param kind Set on success; left untouched otherwise.
 * @param payload Set on success to the payload's bytes, not yet decoded; left untouched otherwise.
 * @param refusal Optional: set to why it was not opened (DiscoveryDatagramRefusal::None on success). The Open form's OtherForm is judged by its framing only: whether its payload decodes is the caller's to check.
 * @return False for another magic or version, the other form, an unknown form or kind, a short datagram, or a seal that does not open under key.
 */
[[nodiscard]] bool unpackDatagram( const QByteArray& datagram, const DiscoveryDatagramKey& key, DiscoveryDatagramKind& kind, QByteArray& payload,
                                   DiscoveryDatagramRefusal* refusal = nullptr );

} // namespace NetworkDiscoveryProtocol

#endif // MM_NETWORKDISCOVERYPROTOCOL_H
