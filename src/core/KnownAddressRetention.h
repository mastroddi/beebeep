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

#ifndef MM_KNOWNADDRESSRETENTION_H
#define MM_KNOWNADDRESSRETENTION_H

#include "KnownAddress.h"

#include <QDateTime>
#include <QHostAddress>
#include <QList>
#include <QString>

/**
 * @class KnownAddressRetention
 * @brief Decides which saved addresses of a peer are kept, which are merged and which are deleted.
 *
 * The rules, applied to each peer's rows:
 *
 * - **One row per network**: an IPv4 /24 or an IPv6 /64 (its scope
 *   aside: link-local addresses of two interfaces are two networks). The
 *   row reached last wins; it carries the host name and the
 *   Origin::ByHand mark of the rows it replaces, so a colleague typed by
 *   name whose DHCP address moved keeps the name and the mark.
 * - **An age**: a Learned row with no link for maxAgeDays is deleted. A
 *   row whose time is unknown counts as expired.
 * - **A count**: at most networksPerUserMax Learned rows per peer, the
 *   most recent ones.
 *
 * **ByHand rows are exempt from the age and from the count**: an address
 * or a name the person typed is a choice, not a memory that grows stale;
 * only a newer link in its own network replaces it.
 *
 * **Deliberately a decision and nothing else**: DatabaseMain carries out
 * the verdict, so the rules are tested without a database.
 */
class KnownAddressRetention
{
public:
  /**
   * @struct Verdict
   * @brief What to do with the rows judged: every row lands in exactly one of kept and removed.
   */
  struct Verdict
  {
    QList<KnownAddress> kept;    /**< The rows that stay, with the name and origin they carry from now on. */
    QList<KnownAddress> changed; /**< The subset of kept whose name or origin differs from what was judged: to be written back. */
    QList<KnownAddress> removed; /**< The rows to delete; only their user and address identify them. */
  };

  /**
   * @brief A retention with its two limits.
   * @param networks_per_user_max The Learned networks kept per peer, at least 1.
   * @param max_age_days The days a Learned row lives without a link, at least 1.
   */
  KnownAddressRetention( int networks_per_user_max, int max_age_days ) noexcept;

  /**
   * @brief The network an address belongs to, as text: the IPv4 /24 or the IPv6 /64, with the IPv6 scope.
   * @param address Any address; an IPv4-mapped IPv6 one counts as its IPv4 form.
   * @return For example "10.0.5.0/24"; empty for a null address.
   */
  [[nodiscard]] static QString networkKey( const QHostAddress& address );

  /**
   * @brief Judges rows of any number of peers.
   * @param rows The rows, each (userUuid, networkAddress) at most once.
   * @param now The present time; an invalid one judges no age.
   * @return Where each row goes.
   */
  [[nodiscard]] Verdict judge( const QList<KnownAddress>& rows, const QDateTime& now ) const;

private:
  /** @brief judge() for the rows of one peer. */
  void judgeOnePeer( const QList<KnownAddress>& rows, const QDateTime& now, Verdict& verdict ) const;

  int m_networksPerUserMax;
  int m_maxAgeDays;
};

#endif // MM_KNOWNADDRESSRETENTION_H
