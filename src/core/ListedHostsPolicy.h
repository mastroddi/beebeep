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

#ifndef MM_LISTEDHOSTSPOLICY_H
#define MM_LISTEDHOSTSPOLICY_H

#include "HostToContact.h"
#include "HostsPolicy.h"

#include <QHash>
#include <QHostAddress>
#include <QList>
#include <QString>

/**
 * @class ListedHostsPolicy
 * @brief Decides whether a direct link with an address, or our Announce to it, is allowed under the administrator's `[HostsFile]` switches.
 *
 * "Listed" means named by the administrator's beehosts.ini, the one beside
 * the rc file -- never by the user's, which an ordinary user writes:
 *
 * - a host line written as an address (its port aside: a link comes from
 *   any port of that host);
 * - a host line written as a name, at the addresses its latest lookup
 *   returned (noteLookedUp()) -- a name not looked up yet lists nothing;
 * - a subnet line, as the whole range it names.
 *
 * `AcceptOnlyFromListed` allows a link, either way, only with a listed
 * address; `AnnounceOnlyToListed` sends our Announce only to one.
 * **An Announce obeys both**: it asks the other side to dial us, and
 * under `AcceptOnlyFromListed` that dial would be refused -- so an
 * unlisted address gets no Announce under either switch.
 *
 * **Direct network links only**: the caller asks about the address a TCP
 * link or a datagram comes from or goes to; a relay and Bluetooth never
 * reach here. With both switches off (the default) every answer is yes
 * and nothing is looked at.
 */
class ListedHostsPolicy
{
public:
  /** @brief Both switches off: everything allowed. */
  ListedHostsPolicy() = default;

  /**
   * @param policy The administrator's switches (RcPolicy::hostsPolicy()).
   * @param administrator_hosts The lines of the administrator's beehosts.ini (BeeHostsFile::parseHostsToContact()), the user's never.
   */
  ListedHostsPolicy( const HostsPolicy& policy, const QList<HostToContact>& administrator_hosts );

  /** @brief True under `AcceptOnlyFromListed`. */
  [[nodiscard]] inline bool acceptsOnlyFromListed() const noexcept { return m_policy.acceptOnlyFromListed; }
  /** @brief True under `AnnounceOnlyToListed`: nothing is broadcast or multicast. */
  [[nodiscard]] inline bool announcesOnlyToListed() const noexcept { return m_policy.announceOnlyToListed; }
  /** @brief False under `[Network] SearchBeyondOwnNetwork=false`: a wider search stays inside our own prefix. */
  [[nodiscard]] inline bool searchesBeyondOwnNetwork() const noexcept { return m_policy.searchBeyondOwnNetwork; }

  /**
   * @brief Whether a network a person added may be searched: not under a list, nor when searches stay inside our own network.
   *
   * The networks to ask are then the administrator's lines only.
   */
  [[nodiscard]] inline bool asksAddedNetworks() const noexcept
  {
    return m_policy.searchBeyondOwnNetwork && !m_policy.acceptOnlyFromListed && !m_policy.announceOnlyToListed;
  }

  /** @brief True when a direct link with address may be made or accepted. */
  [[nodiscard]] bool allowsLinkWith( const QHostAddress& address ) const;

  /** @brief True when our Announce may go to address by unicast (see the class comment: both switches). */
  [[nodiscard]] bool allowsAnnounceTo( const QHostAddress& address ) const;

  /** @brief True when the administrator's list names address (see the class comment). */
  [[nodiscard]] bool isListed( const QHostAddress& address ) const;

  /**
   * @brief Records what a lookup of host_name returned: the name lists those addresses until its next lookup.
   *
   * A name the administrator's list does not hold is ignored, so the
   * caller may report every lookup it makes. An empty list (the lookup
   * failed) lists nothing for the name.
   */
  void noteLookedUp( const QString& host_name, const QList<QHostAddress>& addresses );

  /** @brief Keeps what other had looked up for the names both hold: the list changed, the names did not. */
  void keepLookupsOf( const ListedHostsPolicy& other );

  /** @brief Forgets every lookup: the network was left, and a name may resolve elsewhere on the next one. */
  void forgetLookups();

private:
  HostsPolicy m_policy;
  QList<QHostAddress> m_addresses;                      /**< The host lines written as addresses, compared as comparable() makes them. */
  QList<QPair<QHostAddress, int>> m_subnets;            /**< The subnet lines: network address and prefix length. */
  QHash<QString, QList<QHostAddress>> m_lookedUpByName; /**< Keyed by the lower-case name; every listed name has an entry, empty until looked up. */
};

#endif // MM_LISTEDHOSTSPOLICY_H
