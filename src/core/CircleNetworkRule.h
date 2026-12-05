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


#ifndef MM_CIRCLENETWORKRULE_H
#define MM_CIRCLENETWORKRULE_H

#include <QHash>
#include <QHostAddress>
#include <QList>
#include <QMetaType>
#include <QNetworkAddressEntry>
#include <QString>

#include <functional>

/**
 * @class CircleNetworkRule
 * @brief Whether circles count on a network: only on one classified Private, or on a VPN unless it is marked Public.
 *
 * Circles organise offices, they are not for airports: an Announce carries
 * this node's circles only towards a Private network, an Announce heard on
 * any other is judged as if neither side had circles, and the same holds
 * for a link by the network it runs on. A network not identified yet, an
 * Unclassified one, a Public one and a Public-by-rule one (link-local
 * only) all count as not private.
 *
 * **By our own interface, never by the peer's address**: a peer reached by
 * routing (another subnet of the same office, an address the administrator
 * listed) counts by the class of the interface the system sends to it from,
 * so a multi-subnet office keeps its circles. Promotion to Contact is
 * another rule and stays direct-only.
 *
 * **A VPN is Private by default** (`tun`, `utun`, `wg` interfaces, which
 * discovery never uses as networks of their own): a person or an
 * administrator marks every VPN Public with `[Networks]
 * vpnCirclesPrivate=0`. Discovery over them is not changed by this rule.
 *
 * **On every network, when the person or the administrator chose it**
 * (`[Circles] OnEveryNetwork`): every real interface and local address
 * counts, the Public, Unclassified and not-identified ones as the Private
 * ones -- the circles' names then go out where anyone on the network can
 * read them, which is why it is off unless asked for.
 *
 * Plain value, copied to the network thread. The three questions to the
 * system (an interface's name from its index, the interface owning an
 * address, the source address the system picks towards a destination) are
 * functions a test replaces. With nothing joined, circles count only on a
 * VPN.
 */
class CircleNetworkRule
{
public:
  /** @brief One joined network: the local interface it is reached through, that interface's addresses, and whether it is classified Private. */
  struct Network
  {
    int interfaceIndex{ 0 };
    QList<QNetworkAddressEntry> addressEntries;
    bool isPrivate{ false };
  };

  /** @brief The questions to the system; each defaults to the real one. */
  struct SystemLookups
  {
    std::function<QString( int )> interfaceNameOfIndex;                /**< Empty for an index the system does not know. */
    std::function<QString( const QHostAddress& )> interfaceNameOwning; /**< The name of the interface holding that local address; empty for none. */
    std::function<QHostAddress( const QHostAddress& )> sourceTowards;  /**< The local address the system sends from towards a destination; null when it has no route. */
  };

  /** @brief Nothing joined: circles count only on a VPN. */
  CircleNetworkRule();
  CircleNetworkRule( QList<Network> networks, bool vpn_private, SystemLookups lookups = {} );

  /** @brief Whether name is a VPN interface's: `tun`, `utun` or `wg` at its start, in any case. */
  [[nodiscard]] static bool isVpnInterfaceName( const QString& name );

  /** @brief Whether circles count on the local interface with this index (an Announce heard on it, a broadcast written through it); 0, unknown, is never. */
  [[nodiscard]] bool countsOnInterface( int interface_index ) const;

  /** @brief Whether circles count on the network holding this local address (a link's own end); loopback, this machine, always does. */
  [[nodiscard]] bool countsFromLocalAddress( const QHostAddress& local_address ) const;

  /** @brief Whether circles count towards destination: by the interface the system sends to it from. */
  [[nodiscard]] bool countsTowards( const QHostAddress& destination ) const;

  /**
   * @brief countsTowards(), the answer for each source address kept in by_source: an announce round's many destinations.
   *
   * **Deliberately memoised by source, not by destination**: a round sends
   * to each destination once, but from a handful of local addresses. The
   * route is asked per destination (a connected UDP socket, about 5 us); the
   * answer for its source -- for a source outside every joined network, a
   * scan of every interface, about 80 us on Linux and far more on Windows --
   * once per source. The caller empties by_source at each round and when
   * the rule changes, so a VPN that came up meanwhile counts at the next.
   */
  [[nodiscard]] bool countsTowards( const QHostAddress& destination, QHash<QHostAddress, bool>& by_source ) const;

  /**
   * @brief Whether the network the system sends to destination from is Private (a VPN by the VPN rule; loopback, this
   *        machine, is), whatever setCountsOnEveryNetwork() says: the network's class itself, not where circles count.
   */
  [[nodiscard]] bool isPrivateTowards( const QHostAddress& destination ) const;

  /**
   * @brief This rule with the circle switches pinned: a VPN Private, never "every network" -- "is this network Private for discovery".
   *
   * **Deliberately the person's classification alone**: an administrator's
   * option keyed on it (announcing only on Private networks) must not move
   * with a user's circles settings; the classification logic stays here, once.
   */
  [[nodiscard]] CircleNetworkRule forDiscovery() const;
  /** @brief Whether circles count on every network, whatever its class (see the class's comment). */
  [[nodiscard]] bool countsOnEveryNetwork() const noexcept;
  void setCountsOnEveryNetwork( bool every_network ) noexcept;

private:
  QList<Network> m_networks;
  bool m_vpnPrivate{ true };
  bool m_everyNetwork{ false };
  SystemLookups m_lookups;
};

Q_DECLARE_METATYPE( CircleNetworkRule )

#endif // MM_CIRCLENETWORKRULE_H
