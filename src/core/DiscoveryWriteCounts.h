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

#ifndef MM_DISCOVERYWRITECOUNTS_H
#define MM_DISCOVERYWRITECOUNTS_H

#include <QString>

/**
 * @struct DiscoveryWriteCounts
 * @brief What one discovery round's broadcast writes did: how many were tried, how many went, how many the system refused as unreachable.
 *
 * NetworkBroadcaster::writeDatagram() fills it; SmartLocalNetworkReach
 * reads it. **Deliberately bare camelCase fields**: a plain data holder.
 */
struct DiscoveryWriteCounts
{
  int tried{ 0 };            /**< Broadcast addresses written to. */
  int sent{ 0 };             /**< Writes the socket took whole. */
  int unreachable{ 0 };      /**< Writes the system refused with EHOSTUNREACH or ENETUNREACH (POSIX; never counted elsewhere): the host or the network unreachable. */
  QString lastErrorText;     /**< The system's own text and errno of the last write refused that way; empty when none was. */
};

#endif // MM_DISCOVERYWRITECOUNTS_H
