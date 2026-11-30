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

#ifndef MM_BEEHOSTSFILE_H
#define MM_BEEHOSTSFILE_H

#include "HostToContact.h"
#include "NetworkAddress.h"

#include <QList>
#include <QString>
#include <QStringList>

/**
 * @namespace BeeHostsFile
 * @brief Reads a user-editable beehosts.ini, when one exists: the hosts to contact directly and the addresses to block.
 *
 * Mirrors the legacy codebase's own beehosts.ini (same one-entry-per-line,
 * `#`/`*`/`/` comment convention). Two kinds of line:
 *
 * - `host[:port] [udp|tcp]` names a host to contact directly
 *   (HostToContact): an IPv4/IPv6 address or a host name -- a DNS name, a
 *   local name, a Tailscale MagicDNS name -- looked up again at every
 *   contact. `udp` (the default, and what a legacy line means) sends our
 *   Announce to the host's discovery port; `tcp` dials its listening
 *   port. A file copied unchanged to every computer of a group works:
 *   each installation recognizes its own addresses and skips them.
 * - `a.b.c.d/n [udp]` names an IPv4 subnet to announce to, address by
 *   address (HostToContact::Way::Subnet); `a.b.c.255` is the legacy
 *   spelling of `a.b.c.0/24` and reads the same. `tcp`, a port, IPv6 and
 *   a /31 or /32 are refused with a warning: a subnet line is datagrams
 *   only, to the discovery port, never a dial and never a sweep of a /64.
 * - `!host` names an address to block, fed into exactly the same
 *   in-memory mechanism `--block-address`/the console's `block_address`
 *   command already use. **Host-only, deliberately, unlike those two**: a
 *   `!host:port` line still parses, but the port is dropped with a
 *   warning rather than honored -- narrowing a block to one port only
 *   matters for pinning apart test instances that share one host
 *   (`--block-address`'s own real use case), never for a real user's
 *   "block this peer" entry here, where a stray port would otherwise
 *   silently leave the peer free on every other one. **An address, never
 *   a name**: a block is checked against the address a connection comes
 *   from, and a name could resolve to another address by the time it does.
 *
 * **Deliberately its own file, not folded into `beebeep.rc`
 * (`RcPolicy.h`)**: `beebeep.rc` is a machine-wide lock in a place an
 * ordinary user cannot write for others (`/etc`, beside the executable)
 * -- the wrong trust model
 * entirely for a list a user wants to freely edit themselves (to reach a
 * peer across a routed/VPN subnet, or to silence
 * one specific address); `RcPolicy`'s own class comment already
 * commits it to staying minimal (locking the data folder, nothing else).
 *
 * **Two files of the same form**: the administrator's beehosts.ini beside
 * beebeep.rc always applies, the user's in the data folder adds to it
 * (unless the rc's `[HostsFile] IgnoreUserFile` says otherwise); a block
 * from either wins over a host to contact from either, since a block is
 * checked at every link and every Announce. Only the administrator's lines
 * are "the list" the rc's other two switches speak of (ListedHostsPolicy).
 */
namespace BeeHostsFile
{

/**
 * @brief Parses every `!`-prefixed line in file_path into a host-only NetworkAddress to block.
 *
 * Returns an empty list, not an error, when file_path doesn't exist or
 * can't be opened -- same "no policy configured" shape as
 * `RcPolicy::dataFolderOverride()`. Blank lines and any line whose first
 * non-space character is `#`, `*`, or `/` are comments, silently skipped
 * (the legacy codebase's own beehosts.ini convention). A `!`-prefixed line
 * whose remainder doesn't parse as a host at all is skipped with a
 * warning, not fatal to the rest of the file; one that does parse but
 * also gives a port is still accepted, with a warning -- only the host is
 * kept (see this namespace's own comment for why). Any other, non-`!`
 * line is a host to contact, parseHostsToContact()'s -- skipped here
 * without a word.
 * @param file_path The beehosts.ini path to read, typically `<data folder>/beehosts.ini`.
 */
[[nodiscard]] QList<NetworkAddress> parseBlockedAddresses( const QString& file_path );

/** @brief parseBlockedAddresses() over several files, in their order: the administrator's beside the rc file, then the user's. */
[[nodiscard]] QList<NetworkAddress> parseBlockedAddresses( const QStringList& file_paths );

/**
 * @brief Parses every `host[:port] [udp|tcp]` line and every `a.b.c.d/n [udp]` subnet line in file_path into a host to contact.
 *
 * Same file contract as parseBlockedAddresses(): a missing file is an
 * empty list, comments and blank lines are skipped, a `!` line is a
 * block and skipped here without a word. A line whose host does not
 * parse (HostEndpoint::fromString()), whose way is neither `udp` nor
 * `tcp` (any case), or which says more than those two words is skipped
 * with a warning, never fatal to the rest of the file. A host written
 * twice with the same way and port is kept once, a subnet written twice
 * (in either spelling) once. A subnet line's address is taken as its
 * network's (`10.0.5.7/24` is `10.0.5.0/24`).
 * @param file_path The beehosts.ini path to read, typically `<data folder>/beehosts.ini`.
 */
[[nodiscard]] QList<HostToContact> parseHostsToContact( const QString& file_path );

/**
 * @brief parseHostsToContact() over several files, in their order: the administrator's beside the rc file, then the user's.
 *
 * A host or a subnet written in two files is kept once, where it came first.
 */
[[nodiscard]] QList<HostToContact> parseHostsToContact( const QStringList& file_paths );

} // namespace BeeHostsFile

#endif // MM_BEEHOSTSFILE_H
