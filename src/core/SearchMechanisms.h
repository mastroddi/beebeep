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
#ifndef MM_SEARCHMECHANISMS_H
#define MM_SEARCHMECHANISMS_H

#include <QtGlobal>

/**
 * @struct SearchMechanisms
 * @brief Which ways "Search" looks for users: the LAN, Bluetooth, multicast -- the person's last choice (`[Network] SearchBy*`).
 *
 * **Deliberately one choice for every search the person starts**: Find
 * users' switches, its Search button, the Users list pulled down and the
 * first-contact panel's "Search again" all read and write this one value
 * (Core::searchMechanisms()), so a pull searches the way the switches say.
 * The defaults: the LAN always, Bluetooth on a phone or a tablet (where
 * colleagues around may have no network in common), multicast never (it
 * is opt-in, see NetworkMulticaster). On a desktop Bluetooth's false here
 * is only "no adapter known": until the person chooses, Core turns it on
 * while the adapter is powered (Core::searchMechanisms()).
 */
struct SearchMechanisms
{
  bool network{ true };
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
  bool bluetooth{ true };
#else
  bool bluetooth{ false };
#endif
  bool multicast{ false };

  /** @brief At least one way is on: with none there is nothing to search. */
  [[nodiscard]] constexpr bool any() const noexcept { return network || bluetooth || multicast; }

  [[nodiscard]] friend constexpr bool operator==( const SearchMechanisms&, const SearchMechanisms& ) noexcept = default;
};

#endif // MM_SEARCHMECHANISMS_H
