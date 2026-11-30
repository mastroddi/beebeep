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

#ifndef MM_LINUXPROCNETPARSER_H
#define MM_LINUXPROCNETPARSER_H

#include <QByteArray>
#include <QHash>
#include <QHostAddress>
#include <QString>

/**
 * @namespace LinuxProcNetParser
 * @brief Pure parsers for the Linux kernel's `/proc/net/route` and `/proc/net/arp` text tables, behind LocalNetworkProbe_linux.cpp.
 *
 * **Deliberately separate from the probe and platform-independent**: the
 * formats are fixed kernel text, so they are unit-tested on any machine
 * from captured samples, while the probe itself only reads the two files.
 */
namespace LinuxProcNetParser
{

/**
 * @brief Returns the IPv4 default gateway of each interface, keyed by interface name.
 *
 * A default route is destination 0 with mask 0 and both RTF_UP and
 * RTF_GATEWAY set; with several on one interface (different metrics) the
 * first listed wins. Malformed lines are skipped.
 * @param proc_net_route The whole content of `/proc/net/route`, header line included.
 */
[[nodiscard]] QHash<QString, QHostAddress> defaultGateways( const QByteArray& proc_net_route );

/**
 * @brief Returns the MAC address the ARP cache holds for ip on device, lowercased; empty if absent or not yet resolved.
 * @param proc_net_arp The whole content of `/proc/net/arp`, header line included.
 * @param ip The IPv4 address to look up.
 * @param device The interface name the entry must belong to (e.g. `eth0`).
 */
[[nodiscard]] QString arpHardwareAddress( const QByteArray& proc_net_arp, const QHostAddress& ip, const QString& device );

} // namespace LinuxProcNetParser

#endif // MM_LINUXPROCNETPARSER_H
