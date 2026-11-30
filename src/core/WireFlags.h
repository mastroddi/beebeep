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


#ifndef MM_WIREFLAGS_H
#define MM_WIREFLAGS_H

#include <QDataStream>

/**
 * @namespace WireFlags
 * @brief A yes/no field on the wire as a byte of flags: bit 0 the field, the seven others a later build's.
 *
 * **Deliberately never `stream >> bool`**: QDataStream reads any non-zero
 * byte as true, so a later build that set another bit beside a false
 * would be read as true -- a chunk taken as the last, a download failed.
 * The writer writes 0 or 1, exactly as `stream << bool` did; the reader
 * keeps bit 0 and leaves the rest to whoever defines them.
 */
namespace WireFlags
{

/** @brief Bit 0 of the next byte; false when the stream is short (its status says so). */
[[nodiscard]] inline bool readFirstBit( QDataStream& stream )
{
  quint8 flags = 0;
  stream >> flags;
  return ( flags & 0x01 ) != 0;
}

} // namespace WireFlags

#endif // MM_WIREFLAGS_H
