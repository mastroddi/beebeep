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


#ifndef MM_MESSAGETYPETRAFFIC_H
#define MM_MESSAGETYPETRAFFIC_H

#include <QtGlobal>

/**
 * @struct MessageTypeTraffic
 * @brief What one Message::Type cost on the wire, in both directions, since counting started.
 *
 * **Bytes are wire bytes, not payload bytes**: what a frame actually
 * occupied on the TCP stream -- the length prefix plus the compressed and
 * encrypted body -- so the numbers add up against `ss -tin`'s own
 * `bytes_sent`/`bytes_received` (minus TCP/IP/Ethernet headers, which live
 * below this layer entirely). Counting the plaintext payload instead would
 * measure a size that never travels, and a measurement is of the network,
 * not of the serializer.
 */
struct MessageTypeTraffic
{
  quint64 messagesIn{ 0 };  /**< Frames of this type successfully decoded from the peer. */
  quint64 bytesIn{ 0 };     /**< Wire bytes those frames occupied. */
  quint64 messagesOut{ 0 }; /**< Frames of this type written to the peer. */
  quint64 bytesOut{ 0 };    /**< Wire bytes those frames occupied. */
};

#endif // MM_MESSAGETYPETRAFFIC_H
