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


#ifndef MM_GROUPSIGHTRULE_H
#define MM_GROUPSIGHTRULE_H

#include "CircleList.h"
#include "CoreTypes.h"

#include <QList>
#include <optional>
#include <utility>

/**
 * @class GroupSightRule
 * @brief Whom an admin may put in a group: only people who, pair by pair, share one of the admin's own circles.
 *
 * Each person is known to the admin only by **the admin's circles it
 * shares** -- what a link's declaration tells, never anyone's other
 * circles. Two people sharing one of those surely see each other; two
 * sharing none may still share a circle the admin is not in, and are
 * refused all the same: **a few valid groups refused, no broken group
 * made**. An admin with no circles sees only people with none, who all see
 * each other: nobody is refused then.
 *
 * Pure: the caller states who is in and what each shares (the admin
 * itself among them, sharing all of its circles); the members' order is
 * the caller's, and the first that refuses a candidate is the one named.
 */
class GroupSightRule
{
public:
  /** @brief One person as the admin knows it: its id and the admin's circles it shares. */
  struct Person
  {
    VNumber id{ ID_INVALID }; /**< The person's user id. */
    CircleList shared;        /**< The admin's circles it shares (all of them for the admin itself). */
  };

  /**
   * @brief Whether two people surely see each other, as far as the admin can know.
   * @param admin_has_circles Whether the admin has any circle.
   * @param a One person's circles.
   * @param b The other's.
   */
  [[nodiscard]] static bool together( bool admin_has_circles, const CircleList& a, const CircleList& b );

  /**
   * @brief The first of members that candidate shares none of the admin's circles with; none when it may join.
   * @param admin_has_circles Whether the admin has any circle.
   * @param candidate The person who would join.
   * @param members The group's members in the caller's order, the admin among them; the candidate's own id is skipped.
   */
  [[nodiscard]] static std::optional<VNumber> blockerOf( bool admin_has_circles, const Person& candidate, const QList<Person>& members );

  /** @brief Every pair of members sharing none of the admin's circles, in the members' order, each pair once. */
  [[nodiscard]] static QList<std::pair<VNumber, VNumber>> pairsApart( bool admin_has_circles, const QList<Person>& members );
};

#endif // MM_GROUPSIGHTRULE_H
