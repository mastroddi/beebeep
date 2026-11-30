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

#ifndef MM_ROUTERHARDWAREADDRESS_H
#define MM_ROUTERHARDWAREADDRESS_H

#include <QHostAddress>
#include <QList>
#include <QString>
#include <QVariantMap>

/**
 * @namespace RouterHardwareAddress
 * @brief Picks a gateway's MAC address out of the system's per-service IPv4 states, behind LocalNetworkProbe_mac.cpp's second way of reading it.
 *
 * **Deliberately separate from the reader and platform-independent**, as
 * LinuxProcNetParser: the states come in as plain maps (SystemConfigurationState
 * on macOS, a test's own maps anywhere), so the matching is unit-tested on
 * every machine.
 */
namespace RouterHardwareAddress
{

/** The keys read from one service's IPv4 state. */
inline constexpr char c_interfaceNameKey[] = "InterfaceName";
inline constexpr char c_routerKey[] = "Router";
inline constexpr char c_resolvedAddressKey[] = "ARPResolvedIPAddress";
inline constexpr char c_resolvedHardwareAddressKey[] = "ARPResolvedHardwareAddress";
inline constexpr char c_networkSignatureKey[] = "NetworkSignature";

/**
 * @brief Returns the MAC address one of ipv4_states gives for gateway on interface_name, normalized as NetworkFingerprint does; empty if none.
 *
 * A state counts only when its InterfaceName is interface_name, its router
 * -- Router, or the IPv4.Router of its NetworkSignature when Router is
 * absent -- is gateway, and its ARPResolvedIPAddress, when present, is
 * gateway too: the MAC must be the one the routing table's own gateway has.
 * The MAC is six octets of one or two hex digits; anything else is none.
 */
[[nodiscard]] QString fromServiceStates( const QList<QVariantMap>& ipv4_states, const QString& interface_name, const QHostAddress& gateway );

} // namespace RouterHardwareAddress

#endif // MM_ROUTERHARDWAREADDRESS_H
