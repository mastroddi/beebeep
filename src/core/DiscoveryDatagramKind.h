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


#ifndef MM_DISCOVERYDATAGRAMKIND_H
#define MM_DISCOVERYDATAGRAMKIND_H

#include <QtGlobal>

/**
 * @brief What a discovery datagram carries -- the kind byte of NetworkDiscoveryProtocol's framing.
 *
 * **A byte of the framing, not of the payload**: a payload's first byte is
 * its own format version, so it cannot also say what the payload is. Under
 * a network password the kind is sealed with the payload, so nobody
 * outside the group can tell an Announce from a Bye. **Append-only,
 * explicit values**: a beep and its repair request, and the "please check
 * X" hint, come after Bye.
 */
enum class DiscoveryDatagramKind : quint8
{
  Announce = 0,
  Bye = 1,
  NumDiscoveryDatagramKinds
};

#endif // MM_DISCOVERYDATAGRAMKIND_H
