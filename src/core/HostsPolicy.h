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

#ifndef MM_HOSTSPOLICY_H
#define MM_HOSTSPOLICY_H

/**
 * @struct HostsPolicy
 * @brief The administrator's switches on the addresses this computer contacts: the user's hosts file read or not, links and Announces kept to the administrator's list, a search kept inside our own network.
 *
 * Read from the rc file only (RcPolicy::hostsPolicy(): `[HostsFile]
 * IgnoreUserFile`, `AcceptOnlyFromListed`, `AnnounceOnlyToListed`,
 * `[Network] SearchBeyondOwnNetwork`), never from the user's ini -- an office rule the user could switch off would
 * not be one. "The list" is the administrator's beehosts.ini, the one
 * beside the rc file, never the user's (ListedHostsPolicy). **Direct
 * network links only**: a peer reached through a relay, or over Bluetooth,
 * is not an address this computer connects to, and the switches leave it
 * alone. A plain data holder: bare fields.
 */
struct HostsPolicy
{
  bool ignoreUserFile{ false };       /**< True: the user's beehosts.ini (in the data folder) is not read at all; the administrator's alone applies. */
  bool acceptOnlyFromListed{ false }; /**< True: a link is made only with an address of the administrator's list, either way; a discovery datagram from another address is dropped unread, an old 5.x one is read and its dial refused. */
  bool announceOnlyToListed{ false }; /**< True: nothing is broadcast or multicast, and our Announce goes by unicast only to the administrator's list. */
  bool searchBeyondOwnNetwork{ true }; /**< False: a search at the Medium or Far distance stays inside our own prefix, never the neighbouring networks (SmartUnicastAnnounce::ownSubnetTargets()). */
  bool announceOnlyOnPrivateNetworks{ false }; /**< True: no Announce, Bye or Bonjour registration on a network not Private for discovery (DiscoverySilence); dials and answers to a dial unchanged. */

  [[nodiscard]] bool operator==( const HostsPolicy& other ) const = default;
};

#endif // MM_HOSTSPOLICY_H
