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

#ifndef MM_PEERLINK_H
#define MM_PEERLINK_H

#include "NetworkAddress.h"

#include <QByteArray>
#include <QHostAddress>
#include <QMetaType>
#include <QString>

/**
 * @struct PeerLink
 * @brief One live, ready link to a peer as a manager reports it to Core: its id, the local interface it leaves from, and the addresses at both ends.
 *
 * A TCP link comes from NetworkManager, a Bluetooth LE link from
 * BluetoothManager with Class::Bluetooth, an id of its own and no
 * addresses.
 *
 * A **path** is the local interface plus the remote host (pathKey()):
 * two links on the same path are redundant and one is retired
 * (RedundantLinkSelector), links on different paths are kept.
 */
struct PeerLink
{
  /**
   * @brief What the local interface of a link is, ranked best first: a lower value is a better link.
   *
   * **Local-only, never serialized**, so no explicit values. Loopback ranks
   * first because it only exists between two instances on one machine,
   * where no network is involved at all. Bluetooth ranks last: a few KB/s,
   * the link that still works when no network does.
   */
  enum class Class
  {
    Loopback,
    Ethernet,
    WiFi,
    Other,
    Bluetooth
  };

  quint64 linkId{ 0 };           /**< ConnectionSocket::linkId(), never 0 on a ready TCP link. */
  Class linkClass{ Class::Other };
  QString interfaceName;         /**< The local QNetworkInterface::name() the link leaves from, e.g. "en1"; empty when no interface owns the local address. */
  QHostAddress localAddress;     /**< This side's address on the link, IPv4-mapped IPv6 folded to IPv4. */
  NetworkAddress remoteAddress;  /**< The peer's host on the link (folded the same way) and its listening port. */
  QByteArray staticKey;          /**< The static key the link's handshake proved the peer holds; empty where a manager proves none (a test fixture). */
  quint64 upOrder{ 0 };          /**< This side's count of links as each came up: local, never on the wire, never a clock. 0 where a manager keeps none: then the lowest link id decides. */
  double rttMsecs{ -1.0 };       /**< Smoothed round-trip time kept by PeerLinkTable from Ping/Pong samples; negative until the first one. NetworkManager never fills it. */

  /**
   * Whether this link is still answering, kept by PeerLinkTable from
   * the probe on send.
   *
   * **Every election of the primary honours it** -- the initial rank,
   * the RTT challenge and the re-election when a link is removed --
   * because a link that has stopped answering also stops producing RTT
   * samples, so its last average stays fresh for ever and would
   * otherwise win a challenge and carry messages into a dead socket.
   * **Deliberately not `false` for a link that has simply never been
   * probed**: silence has to be observed, never assumed.
   */
  bool isAnswering{ true };

  /**
   * Whether this link's staticKey is not the one pinned for its user,
   * kept by Core from the two: a pin that changes moves the dispute
   * from one link to another.
   *
   * **A disputed link is never the primary beside an undisputed one**
   * (PeerLinkTable): whoever presents a user's uuid with another key
   * while the real peer is online must not receive what is meant for
   * it. It is the primary only when it is the user's only kind of link
   * -- a reinstall with a new key, where BeeBEEP keeps working.
   * **Deliberately `false` for a link with no staticKey, or a user with
   * no pin**: a dispute has to be observed, never assumed.
   */
  bool isDisputed{ false };

  /** @brief Whether this link proves a key other than pinned_key -- what isDisputed is set from; false when either key is empty. */
  [[nodiscard]] bool provesOtherKeyThan( const QByteArray& pinned_key ) const { return !staticKey.isEmpty() && !pinned_key.isEmpty() && staticKey != pinned_key; }

  /** @brief The path this link runs over: local interface and remote host. */
  [[nodiscard]] QString pathKey() const;

  /** @brief True for a Bluetooth LE link, false for a TCP one. */
  [[nodiscard]] bool isBluetooth() const noexcept { return linkClass == Class::Bluetooth; }

  /**
   * @brief True for a link whose remote address is of the family not preferred: IPv4 when prefer_ipv6, IPv6 otherwise (`[Network] PreferIPv6`).
   *
   * False for a link with no address (Bluetooth), which has no family to
   * lose a tie-break on.
   */
  [[nodiscard]] bool isOfOtherFamily( bool prefer_ipv6 ) const;

  /** @brief A stable English name for linkClass, for logs and the console ("Loopback", "Ethernet", "WiFi", "Other", "Bluetooth"). */
  [[nodiscard]] static QString className( Class link_class );
};

Q_DECLARE_METATYPE( PeerLink )

#endif // MM_PEERLINK_H
