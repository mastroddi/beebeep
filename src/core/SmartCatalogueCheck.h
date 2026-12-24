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

#ifndef MM_SMARTCATALOGUECHECK_H
#define MM_SMARTCATALOGUECHECK_H

struct CatalogueCheckFacts;

/**
 * @class SmartCatalogueCheck
 * @brief Decides whether BeeBEEP reads the catalogue by itself today, to say how many Mini Apps have a newer version.
 *
 * **Never before the person has opened the catalogue once**, and that read
 * succeeded: who never looked at it asks the site nothing, even with a Mini
 * App received from a contact. A list read and found empty counts as read.
 *
 * **Only for who has something to update**: a Mini App of the list is
 * installed here -- or, while the list read is empty, any Mini App is. Who
 * has none asks nothing, and the request, when there is one, never says what
 * is installed.
 *
 * **Never where somebody said no**: no catalogue or one not to be fetched,
 * the check for updates turned off, the games off.
 *
 * **At most once a calendar day**, a read by hand counted too. The day is
 * compared for equality only, and a clock that cannot be believed holds
 * nothing back, as for SmartUpdateNotice::checksToday().
 */
class SmartCatalogueCheck
{
public:
  /** @brief True when the daily read is made, from \p facts alone. */
  [[nodiscard]] static bool readsNow( const CatalogueCheckFacts& facts ) noexcept;
};

#endif // MM_SMARTCATALOGUECHECK_H
