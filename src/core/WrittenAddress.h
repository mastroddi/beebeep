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


#ifndef MM_WRITTENADDRESS_H
#define MM_WRITTENADDRESS_H

#include <QHostAddress>
#include <QString>
#include <QStringView>

/**
 * @brief How an address written by a person, in a field, a file or a command, is read.
 *
 * **Deliberately not QHostAddress( text ) alone**: it reads a part of an IPv4
 * address that begins with 0 as octal, so that `010.033.197.255`, padded to
 * line up in a file, becomes 8.27.197.255, somebody else's network on the
 * Internet, and `192.168.008.1` no address at all. A person means the decimal
 * number, always. An address that comes from the system, a socket or a peer's
 * payload never has such zeros and needs none of this.
 */
namespace WrittenAddress
{
/**
 * @brief text without the zeros before each number, when it is made only of decimal numbers and dots; any other text as it is.
 *
 * A host name, even one that begins with digits, and an IPv6 address are never touched.
 */
[[nodiscard]] QString withoutLeadingZeros( QStringView text );

/** @brief The address text names, its IPv4 numbers read as decimal; null when it names none. */
[[nodiscard]] QHostAddress read( QStringView text );
} // namespace WrittenAddress

#endif // MM_WRITTENADDRESS_H
