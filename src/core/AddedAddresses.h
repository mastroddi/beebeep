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


#ifndef MM_ADDEDADDRESSES_H
#define MM_ADDEDADDRESSES_H

#include "HostToContact.h"

#include <QList>
#include <QStringList>

/**
 * @class AddedAddresses
 * @brief The computers and networks a person added by hand, in the order of adding: what BeeBEEP tries at every start and every search.
 *
 * Pure: Core keeps it in the settings, as one line each in beehosts.ini's
 * own form (HostToContact::toLine()), so it travels in a backup and one
 * reader serves both. **beehosts.ini is never written**: that file is an
 * administrator's or an expert's, this list is the page's.
 *
 * **Bounded**: c_maxUsers computers, and networks for as many /24s as the
 * search asks in all, the hosts file's lines counted first.
 */
class AddedAddresses
{
public:
  static constexpr int c_maxUsers = 64; /**< The computers the list holds. */

  /** @brief What add() did. */
  enum class Added
  {
    New,          /**< It is in the list now. */
    AlreadyThere, /**< It was, or a wider network holds it: to be tried again now. */
    UsersFull,    /**< Refused: c_maxUsers already. */
    NetworksFull  /**< Refused: no room for its /24s. */
  };

  /**
   * @brief Reads a saved list. A line that does not parse, twice there, or beyond the limits is left out.
   * @param lines What toLines() gave, from the settings or a backup: untrusted.
   * @param left_out When given, how many lines were left out.
   */
  [[nodiscard]] static AddedAddresses fromLines( const QStringList& lines, int* left_out = nullptr );

  /** @brief One line per address, as beehosts.ini writes it. */
  [[nodiscard]] QStringList toLines() const;

  /** @brief The addresses, in the order of adding. */
  [[nodiscard]] inline const QList<HostToContact>& hosts() const noexcept { return m_hosts; }

  /**
   * @brief Adds host at the end.
   * @param host A computer (Way::Dial) or a network (Way::Subnet).
   * @param networks_left How many /24s the search still has room for beside this list's: its cap less the hosts file's.
   */
  Added add( const HostToContact& host, int networks_left );

  /** @brief Takes host off. @return False when it was not there. */
  bool remove( const HostToContact& host );

  /** @brief The /24s of every network in the list. */
  [[nodiscard]] int networks() const noexcept;

private:
  QList<HostToContact> m_hosts;
};

#endif // MM_ADDEDADDRESSES_H
