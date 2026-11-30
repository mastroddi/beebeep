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
#ifndef MM_OWNLANADDRESSES_H
#define MM_OWNLANADDRESSES_H

#include <QList>
#include <QNetworkAddressEntry>
#include <QNetworkInterface>

/**
 * @namespace OwnLanAddresses
 * @brief This machine's own addresses in its local networks, as a peer on one of them could dial them.
 */
namespace OwnLanAddresses
{
/**
 * @brief The addresses, with their prefixes, of every interface of network_interfaces (as QNetworkInterface::allInterfaces() reads them) that NetworkInterfaceFilter accepts.
 *
 * **Deliberately no link-local address** (169.254.0.0/16, fe80::/10):
 * every network has the same ones, so a peer could never tell whether it
 * shares the link, and an IPv6 one needs a scope only this machine knows.
 * Read where it is asked, never cached: phones know no network fingerprint,
 * so this is what says which networks they are on.
 */
[[nodiscard]] QList<QNetworkAddressEntry> read( const QList<QNetworkInterface>& network_interfaces );
} // namespace OwnLanAddresses

#endif // MM_OWNLANADDRESSES_H
