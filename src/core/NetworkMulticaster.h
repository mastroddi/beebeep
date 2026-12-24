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

#ifndef MM_NETWORKMULTICASTER_H
#define MM_NETWORKMULTICASTER_H

#include "NetworkAddress.h"
#include "NetworkDefaults.h"
#include "UnicastWriteResult.h"

#include <QHostAddress>
#include <QList>
#include <QNetworkInterface>
#include <QUdpSocket>

#include <functional>

/**
 * @class NetworkMulticaster
 * @brief The multicast transport of the discovery datagrams: writes what it is given to a fixed UDP multicast group, reads what arrives there -- opt-in, unlike NetworkBroadcaster.
 *
 * A separate class, not a mode switch on NetworkBroadcaster: multicast
 * is often disabled or unreliable on corporate/routed networks, so
 * joining it must stay an explicit, on-demand action -- never started
 * automatically by NetworkManager::start() the way subnet broadcast is.
 * **A transport like NetworkBroadcaster**: the datagrams are
 * PresenceAnnouncer's, the format NetworkDiscoveryProtocol's; this class
 * only writes them to the group(s) and hands on what arrives with the
 * magic -- see that class's own comment.
 *
 * **Group-join failure is a warning, not a hard failure.** A host with no
 * multicast-capable interface (or one where the OS/network genuinely
 * blocks it) still ends up with a bound, working UDP socket that can send
 * to the group -- it just will not itself receive anything back. Nothing
 * about that stops startMulticasting() from succeeding, mirroring how
 * NetworkManager::start() already treats NetworkBroadcaster's own bind
 * failure as non-fatal.
 *
 * **Deliberately no per-interface join loop for IPv4** the way the legacy
 * codebase's own Broadcaster did (looping every QNetworkInterface, skipping
 * docker/veth/etc. by name, falling back to the default interface only if
 * every named join failed): a single default-interface joinMulticastGroup()
 * covers the common single-homed case this project targets (a phone or
 * desktop on one Wi-Fi/LAN), and a join failure is already non-fatal here,
 * unlike old BeeBEEP's own strict warning-heavy path. Revisit if a
 * genuinely multi-homed host turns out to need it.
 *
 * **A second, IPv6-specific socket, unlike IPv4**: IPv6 has no broadcast
 * at all -- removed from the protocol family entirely in favor of
 * multicast -- so this class is the *only* possible LAN discovery
 * mechanism on an IPv6-only segment, unlike IPv4 where it is one of two
 * (NetworkBroadcaster being the other). A single dual-stack UDP socket
 * can't join both an IPv4 and an IPv6 multicast group the way
 * QHostAddress::Any works for TCP accept -- group membership is
 * address-family-specific at the socket API level -- so m_socketV6 is a
 * genuinely separate QUdpSocket, bound QHostAddress::AnyIPv6, joining the
 * well-known **link-local** group
 * NetworkDefaults::c_multicastGroupAddressV6 (`ff02::`, scope 1 -- the
 * direct IPv6 analog of "the local subnet", never a routable/global
 * group). Unlike IPv4 multicast, an IPv6 link-local join is meaningless
 * without also naming a specific interface (there is no sane "just pick
 * one" default the way there is for IPv4) -- so, deliberately unlike the
 * single-join simplification above, m_socketV6 joins (and later sends
 * from) *every* interface that isMulticastInterface() accepts -- the ones
 * discovery treats as networks peers are on, multicast-capable -- one join
 * call each; still non-fatal per-interface (and as a whole) if none
 * succeed, same reasoning as the IPv4 case just above.
 */
class NetworkMulticaster : public QObject
{
  Q_OBJECT

public:
  /** @brief Constructs the multicaster; startMulticasting() must still be called to bind and join. */
  explicit NetworkMulticaster( QObject* parent = Q_NULLPTR );

  /**
   * @brief Binds both the IPv4 and IPv6 UDP sockets and joins each's multicast group; sends nothing.
   * @param announce_port This host's TCP listening port -- only the legacy datagram carries it.
   * @param multicast_port UDP port used for the discovery protocol on both sockets, both for binding and as the destination port of sent announcements.
   * @param group_address The IPv4 multicast group to join and announce to. The IPv6 group is always NetworkDefaults::c_multicastGroupAddressV6 -- not parameterized, since nothing so far needs to override it independently of the IPv4 one.
   * @return True if the IPv4 socket was bound -- the return value tracks IPv4 only, unchanged from before IPv6 support existed; a v4 group-join failure, or any part of the IPv6 side failing (bind, or a join on every interface), is a warning only, never reflected here (see the class comment).
   */
  bool startMulticasting( quint16 announce_port, quint16 multicast_port = NetworkDefaults::c_broadcastPort,
                           const QHostAddress& group_address = QHostAddress( QLatin1String( NetworkDefaults::c_multicastGroupAddress ) ) );

  /**
   * @brief Binds and joins only the IPv6 side -- the automatic IPv6 announce NetworkManager::start() runs when IPv6 is preferred.
   *
   * **No IPv4 multicast with it**: the IPv4 subnet broadcast already
   * announces this host at start, and an IPv4 multicast on top would only
   * add a second IPv4 hit per peer. isActive() stays false; isActiveV6()
   * tells whether the socket is bound.
   * @param announce_port This host's TCP listening port -- only the legacy datagram carries it.
   * @param multicast_port UDP port for the discovery protocol, both bound and sent to.
   * @return True if the IPv6 socket was bound; a join failure on every interface is a warning only, as in startMulticasting().
   */
  bool startMulticastingIPv6( quint16 announce_port, quint16 multicast_port = NetworkDefaults::c_broadcastPort );

  /** @brief The TCP port a 5.x is told from now on, when the listener came back on another one while the group is joined. */
  void setAnnouncePort( quint16 announce_port ) noexcept;

  /**
   * @brief Returns whether the IPv6 group is joined, and announced on, an interface with this name, these flags and this type.
   *
   * **Deliberately the discovery filter's rule plus `CanMulticast`**: an
   * interface the broadcaster and the network classifier ignore (a container
   * bridge, a VM network, a tunnel, Apple's AirDrop radio) is not one to
   * announce on either -- a copy of every Announce out of each of them, and
   * a peer heard through one, is what the rule exists to prevent (several
   * simultaneous connections to one peer).
   */
  [[nodiscard]] static bool isMulticastInterface( const QString& name, QNetworkInterface::InterfaceFlags flags, QNetworkInterface::InterfaceType type,
                                                  const QString& human_readable_name = QString() );

  /**
   * @brief Leaves both multicast groups (every joined interface, for IPv6) and closes both UDP sockets.
   */
  void stopMulticasting();

  /**
   * @brief Reports whether the IPv4 UDP socket is currently bound.
   * @return True if startMulticasting() succeeded and stopMulticasting() has not been called since.
   */
  [[nodiscard]] inline bool isActive() const;

  /**
   * @brief Returns the UDP port actually bound by startMulticasting() for IPv4.
   * @return The bound port, or 0 if not currently active.
   */
  [[nodiscard]] inline quint16 boundPort() const;
  /** @brief The port it was started on (0 before): what it listens on and sends from, whatever the bind gave. */
  [[nodiscard]] inline quint16 discoveryPort() const noexcept;

  /**
   * @brief Reports whether the IPv4 multicast group was actually joined -- distinct from isActive(), see the class comment on why a join failure doesn't prevent the socket itself from binding.
   */
  [[nodiscard]] inline bool hasJoinedGroup() const;

  /**
   * @brief Reports whether the IPv6 UDP socket is currently bound -- see isActive()'s own doc comment, same meaning for the IPv6 side.
   */
  [[nodiscard]] inline bool isActiveV6() const;

  /**
   * @brief Returns the UDP port actually bound by startMulticasting() for IPv6.
   * @return The bound port, or 0 if not currently active.
   */
  [[nodiscard]] inline quint16 boundPortV6() const;

  /**
   * @brief Reports whether the IPv6 multicast group was actually joined on at least one real interface -- see the class comment on why IPv6 joins per-interface, unlike IPv4.
   */
  [[nodiscard]] inline bool hasJoinedGroupV6() const;

  /**
   * @brief Writes, out through each interface, the datagram datagram_for() gives it: to the IPv4 group (if bound) and to the IPv6 group on every joined interface.
   * @param datagram_for The framed datagram for a local interface index; empty: nothing written there.
   * @return False if neither socket is bound.
   */
  bool writeDatagram( const std::function<QByteArray( int interface_index )>& datagram_for );

  /**
   * @brief Writes datagram to one address and port, on the socket of its family.
   * @return NotTried if that family's socket is not bound; Lost if it wrote less than the whole datagram.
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

  /** @brief Writes the old `BEE-BEEP` announcement to the IPv4 group, if enabled -- when the search starts or is asked again. */
  void writeLegacyAnnounce();
#endif

signals:
  /**
   * @brief A datagram that starts with the discovery magic arrived, on either group.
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
  void onReadyReadV6();

private:
  /** @brief Binds m_socketV6 and joins the IPv6 group on every interface isMulticastInterface() accepts; false only when the bind fails. */
  bool startIPv6Side();

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  [[nodiscard]] bool isOwnLegacyAnnounce( const QHostAddress& sender_address, quint16 announced_port ) const;
#endif
  void processPendingDatagrams( QUdpSocket& socket );

  QUdpSocket m_socket;
  QHostAddress m_groupAddress;
  quint16 m_announcePort{ 0 };

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  bool m_legacyAnnounceEnabled{ false };
#endif
  quint16 m_multicastPort{ 0 };
  bool m_joinedGroup{ false };

  // IPv6 side -- a genuinely separate socket/group/join set, see the class
  // comment. m_joinedInterfacesV6 doubles as both "which interfaces to
  // leaveMulticastGroup() from on stop" and "which interfaces to write a
  // datagram from" (QNetworkDatagram::setInterfaceIndex(), the
  // only way to pick an outgoing interface for a link-local destination
  // that has no meaning without one).
  QUdpSocket m_socketV6;
  QHostAddress m_groupAddressV6;
  QList<QNetworkInterface> m_joinedInterfacesV6;
};

// Inline Functions
inline bool NetworkMulticaster::isActive() const { return m_socket.state() == QAbstractSocket::BoundState; }
inline quint16 NetworkMulticaster::boundPort() const { return isActive() ? m_socket.localPort() : 0; }
inline quint16 NetworkMulticaster::discoveryPort() const noexcept { return m_multicastPort; }
inline bool NetworkMulticaster::hasJoinedGroup() const { return m_joinedGroup; }
inline bool NetworkMulticaster::isActiveV6() const { return m_socketV6.state() == QAbstractSocket::BoundState; }
inline quint16 NetworkMulticaster::boundPortV6() const { return isActiveV6() ? m_socketV6.localPort() : 0; }
inline bool NetworkMulticaster::hasJoinedGroupV6() const { return !m_joinedInterfacesV6.isEmpty(); }

#endif // MM_NETWORKMULTICASTER_H
