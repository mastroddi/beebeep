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

#ifndef MM_NETWORKDEFAULTS_H
#define MM_NETWORKDEFAULTS_H

#include <QtGlobal>

/**
 * @namespace NetworkDefaults
 * @brief Well-known network ports/addresses shared across NetworkServer, NetworkBroadcaster, NetworkMulticaster and NetworkManager.
 *
 * Deliberately just these few values: unlike the per-class tuning knobs
 * living in ConnectionSocketConfig (which only one class ever reads), these
 * are genuinely public and need to be agreed on by name across several
 * classes, which is what earns them their own small, narrowly-scoped
 * header instead of a catch-all constants file.
 */
namespace NetworkDefaults
{

constexpr quint16 c_listenerPort  = 6475;  /**< Default NetworkServer TCP listening port. */
constexpr quint16 c_broadcastPort = 36475; /**< Default NetworkBroadcaster UDP discovery port, also NetworkMulticaster's default destination port -- multicast group membership, not the port, is what actually gates delivery, so both mechanisms sharing one well-known port is deliberate, not a collision. */

/**
 * Default IPv4 multicast group NetworkMulticaster joins/announces to --
 * the same address the legacy codebase's own Settings::defaultMulticastGroupAddress()
 * shipped (DEFAULT_IPV4_MULTICAST_ADDRESS, "224.0.64.75"), kept for
 * continuity rather than picked arbitrarily. Within the 224.0.0.0/24
 * "administratively scoped"/ad-hoc block routers generally don't forward
 * off a local network, matching NetworkMulticaster's own LAN-only intent.
 */
constexpr auto c_multicastGroupAddress = "224.0.64.75";

/**
 * Default IPv6 multicast group NetworkMulticaster's second, IPv6-specific
 * socket joins/announces to -- no old-codebase precedent to reuse (it
 * never spoke IPv6 multicast at all), so this is a fresh pick. `ff02::`
 * is the link-local scope, the direct IPv6 analog of
 * c_multicastGroupAddress's own "doesn't leave the local network"
 * intent -- IPv6 has no broadcast at all, so this is the *only* mechanism
 * available for IPv6 LAN discovery, not an alternative to one. The
 * specific group id (`4275`) is arbitrary but distinctive, and confirmed
 * against IANA's IPv6 multicast address space registry to not collide
 * with any well-known reserved link-local group (all-nodes ::1,
 * all-routers ::2, OSPF/RIP/EIGRP/PIM/MLDv2/LLMNR/mDNS/etc.).
 */
constexpr auto c_multicastGroupAddressV6 = "ff02::4275";

/**
 * The one shared timing policy behind Core::searchUsers(): how long a
 * user-triggered search runs before Core::searchCompleted() fires and
 * any still-running continuous mechanism (Bluetooth/multicast) is
 * stopped automatically. It is also the default of `[Scaling]
 * announceImmediateCooldownMsecs` (AnnounceConfig), the cooldown
 * between two requested Announces, which was this very constant before
 * it became a parameter. 8s: long enough for a real BLE advertise/scan
 * duty cycle to actually find a nearby phone, short enough that the
 * Search button never looks stuck.
 */
constexpr qint64 c_searchIntervalMs = 8000;

/**
 * Whether Bonjour discovery (`[Network] UseBonjour`, BonjourDiscoverer)
 * is on until the user says otherwise: on for macOS, iOS and Android,
 * where the system runs mDNS anyway and iOS needs it to find peers
 * without the multicast entitlement; off on Windows and Linux, where old
 * 5.x also kept it off.
 */
#if defined( Q_OS_MACOS ) || defined( Q_OS_IOS ) || defined( Q_OS_ANDROID )
constexpr bool c_useBonjourByDefault = true;
#else
constexpr bool c_useBonjourByDefault = false;
#endif

/**
 * @brief Whether the discovery socket listens to BeeBEEP 5.x's multicast group under a network password (NetworkManager::listensForLegacyGroup()).
 *
 * **Not on a phone**: no 5.x runs there, and Android delivers multicast
 * only under a WifiManager lock that costs battery.
 */
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
constexpr bool c_listensForLegacyGroupUnderAPassword = false;
#else
constexpr bool c_listensForLegacyGroupUnderAPassword = true;
#endif

/**
 * Whether IPv6 is preferred over IPv4 (`[Network] PreferIPv6`) until the
 * user says otherwise. Off: a peer reachable over both families is reached
 * over IPv4. Either way, a peer offering only the other family is still
 * reached over that one.
 */
constexpr bool c_preferIPv6ByDefault = false;

/**
 * How long an outbound dial may stay connecting before it is given up as
 * a Timeout (`[Scaling] connectTimeoutMsecs`, KeepaliveConfig and
 * ConnectionSocketConfig) until beebeep.rc, `--param=` or `set_parameter`
 * says otherwise: **7 s on Windows, 5 s elsewhere**. Windows answers a
 * refused dial only after ~4.07 s through Qt -- its own SYN retry after a
 * reset is ~2.0 s, and QTcpSocket takes twice that -- so 5 s left under a
 * second before a refusal became a Timeout, which counts against the
 * prefix (PrefixReachabilityMemory) as silence would. Timeout keeps
 * meaning silence.
 */
#ifdef Q_OS_WIN
constexpr int c_connectTimeoutMsecs = 7000;
#else
constexpr int c_connectTimeoutMsecs = 5000;
#endif

/**
 * @brief Accepted connections not ready for use yet, from every host together -- the `inboundNotReadyMax` parameter's default.
 *
 * Each may hold up to `pendingBytesBeforeIdentityMax` (4 MiB) before its
 * peer is known: 64 x 4 MiB = 256 MiB on a desktop or the relay, a
 * phone's whole budget -- so 16 there, 64 MiB.
 */
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
constexpr int c_inboundNotReadyMax = 16;
#else
constexpr int c_inboundNotReadyMax = 64;
#endif

/**
 * @brief How long a peer has, once its link is up, to present itself: its identity on the link, then its circles in Core.
 *
 * **One number for both**: either silence means the same thing -- the peer
 * did not say who it is in time -- and the link closes with its reason.
 */
constexpr qint64 c_identityWaitMsecs = 5000;

} // namespace NetworkDefaults

#endif // MM_NETWORKDEFAULTS_H
