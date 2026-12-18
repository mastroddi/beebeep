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

#ifndef MM_NETWORKBROADCASTER_H
#define MM_NETWORKBROADCASTER_H

#include "DiscoveryWriteCounts.h"
#include "NetworkAddress.h"
#include "UnicastWriteResult.h"

#include <QByteArray>
#include <QHostAddress>
#include <QSet>
#include <QUdpSocket>

#include <functional>

/**
 * @class NetworkBroadcaster
 * @brief The IPv4 subnet-broadcast transport of the discovery datagrams: writes what it is given to every local subnet, reads what arrives on the discovery port.
 *
 * **A transport, nothing more**: what to send and when is
 * PresenceAnnouncer's, and what a datagram means is
 * NetworkDiscoveryProtocol's. It writes a datagram to the broadcast
 * address of every peer interface's subnet (writeDatagram()), or to one
 * address (writeUnicast(), a newcomer's answer), and hands on every
 * datagram that starts with the BeeBEEP magic, with its sender's
 * address and port and the local interface it arrived on
 * (datagramReceived()). It builds no announcement of its own, filters
 * none out and keeps no cooldown between sends (the cooldown is
 * SmartAnnounceSchedule's, "our own" is known by uuid).
 *
 * Deliberately does not deduplicate anything: a multi-homed host
 * broadcasts on each of its subnets and can be heard more than once, at
 * different addresses, by the same peer -- recognizing the same peer is the
 * job of whoever owns the connections.
 *
 * With the legacy bridge built in and enabled, a datagram without the
 * magic is tried as the old BeeBEEP 5.x `BEE-BEEP` one, and
 * writeLegacyAnnounce() sends ours.
 */
class NetworkBroadcaster : public QObject
{
  Q_OBJECT

public:
  explicit NetworkBroadcaster( QObject* parent = Q_NULLPTR );

  /**
   * @brief Binds the UDP discovery socket; sends nothing.
   * @param announce_port This host's TCP listening port -- only the legacy datagram carries it, and only it tells an old peer's datagram from our own.
   * @param broadcast_port The UDP discovery port, bound and written to.
   * @return True if the socket was bound.
   */
  bool startBroadcasting( quint16 announce_port, quint16 broadcast_port = 36475 );

  /** @brief Closes the UDP socket. */
  void stopBroadcasting();

  /** @brief Whether the UDP discovery socket is bound. */
  [[nodiscard]] inline bool isActive() const;

  /** @brief The UDP port bound by startBroadcasting(), or 0 if not active. */
  [[nodiscard]] inline quint16 boundPort() const;
  /** @brief The port it was started on (0 before): what it listens on and sends from, whatever the bind gave. */
  [[nodiscard]] inline quint16 discoveryPort() const noexcept;

  /**
   * @brief Writes, to the broadcast address of every peer interface's subnet on the discovery port, the datagram datagram_for() gives that interface.
   *
   * **Always one datagram per interface**: each network hears its own
   * (an Announce id of its own, circle tokens only where they count).
   * @param datagram_for The framed datagram for a local interface index; empty: nothing written there.
   * @return What the writes did: none tried when the socket is not bound or no interface has a broadcast address.
   */
  DiscoveryWriteCounts writeDatagram( const std::function<QByteArray( int interface_index )>& datagram_for );

  /**
   * @brief Writes datagram to one IPv4 address and port.
   * @return NotTried if the socket is not bound or the address is not IPv4; Lost if the socket wrote less than the whole datagram.
   */
  UnicastWriteResult writeUnicast( const QByteArray& datagram, const QHostAddress& address, quint16 port );

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  /**
   * @brief Also recognizes the old BeeBEEP 5.x `BEE-BEEP` datagram; off by default.
   *
   * A received datagram without the magic is then tried as an old one and
   * reported through legacyPeerFound().
   */
  inline void setLegacyAnnounceEnabled( bool enabled ) noexcept { m_legacyAnnounceEnabled = enabled; }

  /** @brief Writes the old `BEE-BEEP` announcement to every subnet, if enabled -- at start, on a search and when the network comes back. */
  void writeLegacyAnnounce();

  /**
   * @brief Writes the old `BEE-BEEP` announcement to one IPv4 address and port, if enabled -- a search's unicast target where BeeBEEP 5.x is a fact.
   * @return False if not enabled, the socket is not bound or the address is not IPv4.
   */
  bool writeLegacyUnicast( const QHostAddress& address, quint16 port );

  /**
   * @brief Makes the bound socket a member of group on exactly the interfaces named, listening only: joins the new, leaves the gone.
   *
   * **Deliberately this socket**: bound to the discovery port, which is
   * BeeBEEP 5.x's multicast port too, so what the group carries arrives
   * where every 5.x datagram is read already -- a datagram heard by
   * multicast is a fact of a 5.x like a broadcast one. Nothing is written
   * to the group: the only packet a membership costs is the system's IGMP
   * report.
   * @param group The multicast group's address.
   * @param interface_indexes QNetworkInterface::index() values; empty leaves every one.
   * @return The indexes whose join failed (multicast off on that network, an interface gone): left out, tried again at the next call.
   */
  QList<int> listenToGroup( const QHostAddress& group, const QList<int>& interface_indexes );

  /** @brief The interfaces the socket is a member of the group on, sorted. */
  [[nodiscard]] QList<int> groupInterfaces() const;
#endif

signals:
  /**
   * @brief A datagram that starts with the discovery magic arrived.
   * @param interface_index The local interface it arrived on (0 if the platform cannot tell).
   * @param destination_address The address it was sent to: one of ours, a broadcast or a multicast group; null if the platform cannot tell.
   */
  void datagramReceived( const QByteArray& datagram, const QHostAddress& sender_address, quint16 sender_port, int interface_index,
                         const QHostAddress& destination_address );

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  /** @brief An old BeeBEEP 5.x peer announced itself; dial it with the legacy protocol. */
  void legacyPeerFound( const NetworkAddress& network_address );
#endif

private slots:
  void onReadyRead();

private:
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  [[nodiscard]] bool isOwnLegacyAnnounce( const QHostAddress& sender_address, quint16 announced_port ) const;
#endif
  [[nodiscard]] static QList<QHostAddress> localBroadcastAddresses();
  /** Adds one broadcast write to counts: written is what QUdpSocket::writeDatagram() returned for datagram to target; a failed one is read for its errno. */
  void countWrite( DiscoveryWriteCounts& counts, qint64 written, const QByteArray& datagram, const QHostAddress& target );

  QUdpSocket m_socket;
  quint16 m_announcePort{ 0 };
  quint16 m_broadcastPort{ 0 };

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  bool m_legacyAnnounceEnabled{ false };
  QHostAddress m_listenedGroup; /**< The group listenToGroup() joined, null before. */
  QSet<int> m_groupInterfaces;  /**< The interfaces it is a member on. */
#endif
};

// Inline Functions
inline bool NetworkBroadcaster::isActive() const { return m_socket.state() == QAbstractSocket::BoundState; }
inline quint16 NetworkBroadcaster::boundPort() const { return isActive() ? m_socket.localPort() : 0; }
inline quint16 NetworkBroadcaster::discoveryPort() const noexcept { return m_broadcastPort; }

#endif // MM_NETWORKBROADCASTER_H
