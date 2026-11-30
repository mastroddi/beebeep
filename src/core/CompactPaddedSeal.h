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


#ifndef MM_COMPACTPADDEDSEAL_H
#define MM_COMPACTPADDEDSEAL_H

#include <QByteArray>
#include <QList>

class CompactPairKeys;

/**
 * @namespace CompactPaddedSeal
 * @brief Seals a content to one contact and cuts it for a link, padded so that every packet has the link's full size.
 *
 * A Sealed packet's length would say how long the text is. Every content
 * reader ignores the bytes after its last field, so zero bytes appended to
 * the content inside the ciphertext change nothing for the recipient and
 * hide the length from everybody else: a packet that fits one is filled to
 * the link's packet size, a longer one to a whole number of pieces, the
 * last piece as long as its siblings.
 *
 * **Deliberately the link's choice**: on Bluetooth a padded packet costs no
 * extra write; a link that counts its airtime may seal without padding.
 */
namespace CompactPaddedSeal
{

/** @brief The size a sealed envelope of sealed_size bytes is padded to on a link of packet_size bytes a packet. */
[[nodiscard]] qsizetype paddedSize( qsizetype sealed_size, qsizetype packet_size ) noexcept;

/**
 * @brief Seals content from the local side of keys, padded, and cuts it into the link's packets.
 * @param keys The pair's keys, derived at the sender.
 * @param content_kind A CompactContentKind; 0 is refused.
 * @param content The content's bytes.
 * @param packet_size The most bytes one packet of the link holds.
 * @param max_pieces The link's most pieces a message.
 * @param ok Set to true on success.
 * @return One Sealed packet, or its Fragment packets in order, each packet_size bytes; empty when sealing fails or it needs more than max_pieces.
 */
[[nodiscard]] QList<QByteArray> packets( const CompactPairKeys& keys, quint8 content_kind, const QByteArray& content, qsizetype packet_size, int max_pieces, bool* ok = nullptr );

} // namespace CompactPaddedSeal

#endif // MM_COMPACTPADDEDSEAL_H
