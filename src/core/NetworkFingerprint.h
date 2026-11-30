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

#ifndef MM_NETWORKFINGERPRINT_H
#define MM_NETWORKFINGERPRINT_H

#include "JoinedNetwork.h"

#include <QNetworkInterface>
#include <QString>
#include <QUuid>

/**
 * @namespace NetworkFingerprint
 * @brief How a network is recognized again, shared by every LocalNetworkProbe platform file.
 *
 * A networkId is a prefixed string, so fingerprints of different kinds can
 * never collide:
 * - `gateway:<mac>` -- the MAC address of the interface's default gateway
 *   (Linux, macOS). Stable across the access points of one office, unlike a
 *   BSSID; not cloned by a hotspot that merely copies a Wi-Fi name.
 * - `system:<uuid>` -- the id the operating system itself gives the network
 *   (Windows' Network List Manager), the same one it classifies.
 * - `ssid:<gateway IPv4>|<subnet>|<Wi-Fi name>` -- a phone's Wi-Fi (Android):
 *   its gateway's MAC cannot be read there, the name can, with the precise
 *   location permission. The gateway's address and the subnet keep two
 *   Wi-Fi with the same factory name in different places apart; **not the
 *   BSSID**, which changes with each access point of an office and each
 *   repeater of a home. **The name last**: an SSID may hold any character.
 * - `subnet:<interface mac>/<subnet>` -- the fallback for an interface with
 *   no default gateway (an isolated LAN). **Deliberately weaker**: the same
 *   private subnet exists in countless places, so the local interface's own
 *   MAC is mixed in to keep at least "this machine, this port or adapter".
 */
namespace NetworkFingerprint
{

/** @brief Returns whether network_interface is one peers can be on (NetworkInterfaceFilter::isPeerInterface()) and has at least one address. */
[[nodiscard]] bool isUsableInterface( const QNetworkInterface& network_interface );

/**
 * @brief Returns the plain word for network_interface's kind: "Wi-Fi", "Ethernet", or its own name for anything else.
 *
 * **Deliberately not translated**: both are the words every OS already
 * shows, and the result is stored as a network's name.
 */
[[nodiscard]] QString interfaceKindName( const QNetworkInterface& network_interface );

/**
 * @brief Returns hardware_address lowercased with ':' separators, each octet two hex digits ("AA-BB-..", "aa:bb:.." and "a:b:.." all become "0a:0b:..").
 *
 * **Deliberately the one place** a MAC takes its canonical form: one network
 * is one id whichever reader saw its gateway -- a routing table's two
 * digits an octet, or a system service that drops an octet's leading zero.
 */
[[nodiscard]] QString normalizedHardwareAddress( const QString& hardware_address );

/** @brief Returns the `gateway:` fingerprint for a gateway's MAC address; empty for an empty or all-zero address. */
[[nodiscard]] QString fromGatewayHardwareAddress( const QString& hardware_address );

/** @brief Returns the `ssid:` fingerprint of a Wi-Fi from its gateway's IPv4 address, its subnet ("192.168.1.0/24") and its name; empty when any of the three is empty. */
[[nodiscard]] QString fromWifi( const QString& gateway, const QString& subnet, const QString& ssid );
/** @brief Returns the `system:` fingerprint for an operating-system network id; empty for a null uuid. */
[[nodiscard]] QString fromSystemNetworkId( const QUuid& system_network_id );

/** @brief Returns the subnet an address entry belongs to, as "192.168.1.0/24" (or its IPv6 counterpart); empty if the entry has no address. */
[[nodiscard]] QString subnetText( const QNetworkAddressEntry& entry );

/**
 * @brief Returns the address entry that best names network_interface's subnet: the first IPv4 one, else the first non-link-local IPv6 one, else the first.
 */
[[nodiscard]] QNetworkAddressEntry preferredEntry( const QNetworkInterface& network_interface );

/** @brief The same choice among entries, as a JoinedNetwork carries them: the first IPv4 one, else the first non-link-local IPv6 one, else the first. */
[[nodiscard]] QNetworkAddressEntry preferredEntry( const QList<QNetworkAddressEntry>& entries );

/**
 * @brief Returns network_interface as a JoinedNetwork identified by the `subnet:` fallback.
 *
 * Index, address entries and a "<Wi-Fi|Ethernet|interface> (<subnet>)" name are filled
 * in; a platform probe then replaces networkId (and possibly name) when it
 * has something better.
 */
[[nodiscard]] JoinedNetwork subnetFallbackNetwork( const QNetworkInterface& network_interface );

} // namespace NetworkFingerprint

#endif // MM_NETWORKFINGERPRINT_H
