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


#ifndef MM_DISCOVERYSILENCE_H
#define MM_DISCOVERYSILENCE_H

#include "CircleNetworkRule.h"
#include "JoinedNetwork.h"

#include <QHostAddress>
#include <QList>
#include <QString>
#include <QStringList>

#include <functional>

/**
 * @class DiscoverySilence
 * @brief The administrator's "announce only on Private networks": where an Announce, a Bye or a Bonjour registration may go.
 *
 * `[Network] AnnounceOnlyOnPrivateNetworks` (rc only, off by default) keeps
 * BeeBEEP from saying it is here on a network that is not Private for
 * discovery: one the operating system or the person classified Private, or
 * a VPN (CircleNetworkRule::forDiscovery()). A Public network, one with only
 * link-local addresses and **one not classified yet** are kept silent: an
 * administrator who chose this wants the safe side. What is heard is still
 * read, a dial still made and answered: a person can still reach us by an
 * address.
 *
 * Off, every answer is yes and nothing is looked at.
 */
class DiscoverySilence
{
public:
  /** @brief The name the system gives an interface index ("en0", "wlan0"), never a network's own name: an SSID can name a person. */
  using InterfaceNameOf = std::function<QString( int )>;

  /** @param interface_name_of Empty: QNetworkInterface's. */
  explicit DiscoverySilence( InterfaceNameOf interface_name_of = {} );

  /** @brief The administrator's switch (HostsPolicy::announceOnlyOnPrivateNetworks). */
  void setEnabled( bool enabled ) noexcept;
  [[nodiscard]] bool isEnabled() const noexcept;

  /** @brief The circles rule in force (NetworkManager::setCircleNetworkRule()); its forDiscovery() copy is kept. */
  void setRule( const CircleNetworkRule& rule );

  /** @brief The networks joined now (NetworkManager::setJoinedNetworks()): what Bonjour and the log are judged by. */
  void setJoinedNetworks( const QList<JoinedNetwork>& joined_networks );

  /** @brief Whether a broadcast or multicast Announce or Bye goes out of the interface of that index. */
  [[nodiscard]] bool sendsOnInterface( int interface_index ) const;

  /** @brief Whether a unicast Announce goes to destination, judged by the interface the system sends to it from. */
  [[nodiscard]] bool sendsTowards( const QHostAddress& destination ) const;

  /** @brief Whether the Bonjour service may be registered: off, or every network joined is Private (one registration covers every interface). */
  [[nodiscard]] bool allowsBonjourRegistration() const;

  /** @brief The joined networks kept silent, each named "<interface> <subnet>" ("en0 192.168.1.0/24"); empty when off. */
  [[nodiscard]] QStringList silencedNetworks() const;

private:
  InterfaceNameOf m_interfaceNameOf;
  bool m_enabled{ false };
  CircleNetworkRule m_rule;
  QList<JoinedNetwork> m_joinedNetworks;
};

#endif // MM_DISCOVERYSILENCE_H
