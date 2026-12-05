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


#ifndef MM_CIRCLESIGHT_H
#define MM_CIRCLESIGHT_H

#include "CircleList.h"
#include "NodeClass.h"

/**
 * @class CircleSight
 * @brief Decides whether two installations are in sight of each other by their circles -- the one place circles are compared.
 *
 * X **accepts** Y when X has no circles or the two share one; X and Y
 * are **in sight** when each accepts the other. So an installation with
 * no circles sees the others with none, as BeeBEEP does without circles,
 * and one with circles sees only who shares one of them. Two
 * installations in sight behave as if circles did not exist; two out of
 * sight do not exist for each other.
 *
 * **Always a filter, no switch**: circles that only labelled people
 * would be a second idea for the user to learn, for little use.
 * **One side with circles is enough** to put two out of sight, so sight
 * is symmetric: a peer that would refuse me is not shown to me either,
 * and removing one's circles shows fewer people, never more. **Sight is
 * not transitive**: A may see B and C while B and C, sharing nothing, do
 * not see each other.
 *
 * **The relay's exception**: a node of class NodeClass::Relay -- the
 * headless relay product -- has no circles and is accepted by everyone,
 * and accepts everyone: it is infrastructure nobody sits at, and whoever
 * installs one expects it to carry whatever passes. The class decides,
 * never what a relay might claim as circles. An ordinary installation
 * that relays is a user like any other and follows its own circles.
 *
 * **Half the rule for a BeeBEEP 5 peer**: its wire carries its
 * workgroups but not whether it filters by them, so only accepts() is
 * asked, ours.
 *
 * Pure: call sites state the facts of both sides, nothing else.
 */
class CircleSight
{
public:
  /** @brief What one side declares: its circles and its node class. */
  struct Facts
  {
    CircleList circles;
    NodeClass nodeClass{ NodeClass::Standard };
  };

  /** @brief True when me accepts other: either is a relay, me has no circles, or they share one. */
  [[nodiscard]] static bool accepts( const Facts& me, const Facts& other );

  /** @brief True when each side accepts the other. */
  [[nodiscard]] static bool inSight( const Facts& one, const Facts& other );

  /**
   * @brief What an anonymous Announce lets a receiver know of its sender's circles (CircleToken).
   *
   * Not the names: only which of the receiver's own circles the sender
   * shares, and how many circles it has.
   */
  struct HeardFacts
  {
    CircleList sharedWithMe;                    /**< Mine whose token the sender carries. */
    int circleCount{ 0 };                       /**< How many tokens it carries. */
    NodeClass nodeClass{ NodeClass::Standard }; /**< Relay when its relay flag is set. */
  };

  /** @brief inSight() for a sender known only by its tokens: the same rule, both ways. */
  [[nodiscard]] static bool inSight( const Facts& me, const HeardFacts& other );

  /**
   * @brief What an Announce's tokens tell against mine: only my announced circles (CircleList::announced()) can match.
   * @param mine My circles; past the first ten they count here only.
   * @param tokens The Announce's circle tokens.
   * @param announce_id The Announce's id, the tokens' salt.
   * @param relay The Announce's relay flag.
   */
  [[nodiscard]] static HeardFacts heard( const CircleList& mine, const QList<QByteArray>& tokens, const QByteArray& announce_id, bool relay );
};

#endif // MM_CIRCLESIGHT_H
