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
#ifndef MM_UNICASTWRITERESULT_H
#define MM_UNICASTWRITERESULT_H

#include <QtGlobal>

/**
 * @brief What became of one discovery datagram written to one address: NetworkBroadcaster's and NetworkMulticaster's writeUnicast().
 *
 * **Lost is not NotTried**: NotTried means no socket of that family was
 * there (not bound, or the wrong family) and the caller may try another;
 * Lost means the socket took the datagram and wrote less than all of it --
 * a full send buffer (EAGAIN) or a datagram over the bound -- and nothing
 * will try it again: a lost answer to a newcomer is only seen as this
 * counter (NetworkStats::unicastWritesLost). Explicit values.
 */
enum class UnicastWriteResult : quint8
{
  Sent = 0,
  NotTried = 1,
  Lost = 2
};

#endif // MM_UNICASTWRITERESULT_H
