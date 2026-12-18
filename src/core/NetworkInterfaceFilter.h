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

#ifndef MM_NETWORKINTERFACEFILTER_H
#define MM_NETWORKINTERFACEFILTER_H

#include <QNetworkInterface>
#include <QString>

/**
 * @namespace NetworkInterfaceFilter
 * @brief Which local interfaces BeeBEEP treats as networks peers can be on: the one rule shared by LAN discovery (NetworkBroadcaster) and the joined networks' reading (NetworkFingerprint).
 *
 * **Deliberately one rule for both**: a container bridge or VPN interface
 * discovery ignores is not a network the user should be asked to classify
 * either -- and a probe that did count them would store a new network row
 * for every container's `veth` interface, each with a fresh MAC.
 */
namespace NetworkInterfaceFilter
{

/**
 * @brief Returns whether network_interface is up, running, not loopback, not point-to-point, not of a kind that is never a local network (isNeverALanType()) and not excluded by name (isExcludedInterfaceName()).
 *
 * **Deliberately no point-to-point link** (QNetworkInterface::IsPointToPoint):
 * mobile data, a carrier's tunnel, a VPN or an overlay all carry the flag
 * on Linux and Android, a Wi-Fi or a cable never does, so it refuses the
 * next maker's name the list does not know. The names stay as the
 * backstop where a platform does not report the flag (Windows).
 *
 * The name list (see isExcludedInterfaceName()) started from the legacy
 * codebase's NetworkMonitor: QNetworkInterface::Virtual
 * alone isn't reliable on every platform (a container bridge can report a
 * real broadcast address and still not be "Virtual" in Qt's sense), and
 * discovering across one of these is worse than missing a peer --
 * broadcasting to a peer through both its real interface and a bridge
 * produced several simultaneous connections to the same peer (two real
 * instances on one machine with Docker installed), which the
 * duplicate-connection dedup, built for exactly two, doesn't converge on.
 */
[[nodiscard]] bool isPeerInterface( const QNetworkInterface& network_interface );

/**
 * @brief The same rule over the facts it reads -- the name, the flags, the Qt type and the human-readable name -- so a caller (or a test) can ask about an interface it only describes.
 *
 * **Deliberately a second overload, not a separate rule**: the
 * QNetworkInterface one forwards here, so what discovery, classification
 * and the multicast join decide cannot drift apart.
 */
[[nodiscard]] bool isPeerInterface( const QString& name, QNetworkInterface::InterfaceFlags flags, QNetworkInterface::InterfaceType type,
                                   const QString& human_readable_name = QString() );

/**
 * @brief Why the rule refuses an interface with these facts -- a short English phrase for the log -- or nullptr when it accepts it.
 *
 * In order: not up, not running, loopback, point-to-point, a kind that is never a local
 * network (isNeverALanType()), a name that is never one
 * (isExcludedInterfaceName(), or isExcludedHumanReadableName() for the
 * human-readable one). isPeerInterface() is this returning nullptr.
 */
[[nodiscard]] const char* refusal( const QString& name, QNetworkInterface::InterfaceFlags flags, QNetworkInterface::InterfaceType type,
                                   const QString& human_readable_name = QString() );

/**
 * @brief Returns whether Qt's type for an interface says it is never a network peers are on: virtual, PPP, SLIP, a modem (Phonet), WiMAX.
 *
 * **Deliberately a deny list, not an allow list of Ethernet and Wi-Fi**:
 * Qt has no type for mobile data (Android's `rmnet` comes as Unknown, its
 * Wi-Fi may come as Ethernet), so an allow list would refuse real local
 * networks a platform reports as Unknown. Mobile data is caught by name.
 */
[[nodiscard]] bool isNeverALanType( QNetworkInterface::InterfaceType type ) noexcept;

/**
 * @brief Returns whether an interface named name is never a network peers are on, whatever its flags say.
 *
 * BeeBEEP offers and uses only local networks -- Wi-Fi or a cable --
 * never mobile data or a routed VPN: a carrier's NAT address or a public
 * IPv6 address is not a network a neighbour shares.
 * - containers and virtual machines: `docker`, `veth`, `virbr`, `br-`
 *   (Docker's bridges; a `br0` is a real bridge and stays), `vboxnet`,
 *   `vmnet`;
 * - tunnels, VPNs and overlays: `tun`, Apple's `utun` (VPNs, iCloud
 *   Private Relay, Tailscale on macOS), `ppp`, `ipsec` (Apple's IKEv2),
 *   `wg` (WireGuard), `nordlynx` (a WireGuard client's own name),
 *   `tailscale` (Linux's `tailscale0`), `zt` and `feth` (ZeroTier on Linux
 *   and macOS). **Deliberately every routed VPN and overlay**: it is not
 *   a LAN and discovery never worked on it (no broadcast or multicast), an
 *   address of it offered unasked is needless exposure, switching it on
 *   and off would change the network's fingerprint, and Tailscale's
 *   100.64.0.0/10 is also carrier NAT's. A peer behind one is still
 *   reached by its address typed in;
 * - Apple's `awdl` (AirDrop's peer-to-peer radio) and `llw` (low-latency
 *   WLAN), both reported by Qt as Wi-Fi;
 * - mobile data: `rmnet`/`r_rmnet` (Qualcomm), `ccmni` (MediaTek),
 *   `pdp_ip` (iOS), `wwan` (Linux's ModemManager, Windows' mobile
 *   broadband), and `v4-` -- Android's CLAT, the IPv4 that 464XLAT adds
 *   over an IPv6-only network. **Deliberately also `v4-wlan0`**, the CLAT
 *   on an IPv6-only Wi-Fi: its 192.0.0.x address is never a LAN;
 * - a carrier's `epdg` (the IPsec tunnel of Wi-Fi calling, up beside
 *   Wi-Fi on a phone) and Linux's `dummy`, both seen up on an Android
 *   phone, where Qt types every interface Unknown -- so there the rule
 *   works by name alone.
 *
 * **Deliberately not `tap`**: a TAP adapter is a layer-2 bridge, often a
 * bridged VPN that puts the machine on a real remote LAN, so peers can be
 * found there -- as BeeBEEP 5.9.2 also allows again. Case-insensitive, by
 * prefix.
 */
[[nodiscard]] bool isExcludedInterfaceName( const QString& name );

/**
 * @brief Returns whether an interface's human-readable name says it is an overlay VPN: Tailscale or ZeroTier, case-insensitive, by prefix.
 *
 * On Windows QNetworkInterface::name() is the adapter's LUID name, which
 * does not say whose adapter it is; humanReadableName() does ("Tailscale",
 * "ZeroTier One [network id]"). Elsewhere the two are the same name.
 * **Deliberately its own short list, not isExcludedInterfaceName()'s**:
 * Windows names Hyper-V's switches "vEthernet (...)", and the `veth`
 * prefix would refuse an external switch, which is the host's real LAN.
 */
[[nodiscard]] bool isExcludedHumanReadableName( const QString& human_readable_name );

} // namespace NetworkInterfaceFilter

#endif // MM_NETWORKINTERFACEFILTER_H
