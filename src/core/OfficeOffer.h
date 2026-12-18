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


#ifndef MM_OFFICEOFFER_H
#define MM_OFFICEOFFER_H

#include "OfficeSwitches.h"

/**
 * @class OfficeOffer
 * @brief Whether the Users list, empty, offers to turn Office off or on again, from the evidence heard: never a switch turned by itself.
 *
 * **Only while nobody is online**: a list with people in it asks
 * nothing. **Nothing while the administrator locked Office.**
 *
 * - *Turn Office off* when what is in use hides people who are around:
 *   the network password applies and computers under another password are
 *   heard, or the circles are in use and a peer is out of sight.
 * - *Turn on again* what is off when the evidence says it would meet
 *   people: our own saved password heard while it does not apply (and the
 *   master's on would apply it), or circles named and not in use while a
 *   peer is out of sight -- a peer with circles closes one that declares
 *   none. The master if it is off, otherwise the circles' pause.
 *
 * **Deliberately one offer, turning off first**: when both hold, what is
 * in use already hides someone, and turning it off is what the person can
 * judge by what then appears.
 *
 * Pure: the caller states the facts.
 */
class OfficeOffer
{
public:
  /** @brief The offer; explicit values, said to the console by word. */
  enum Offer
  {
    None = 0,            /**< Nothing to offer. */
    TurnOfficeOff = 1,   /**< "Turn Office off". */
    TurnOfficeOn = 2,    /**< The master is off: "Turn Office on". */
    UseCirclesAgain = 3, /**< The master is on and the circles paused: "Use circles again". */
    NumOffers
  };

  /** @brief The facts: Office's switches and what the network heard. */
  struct Facts
  {
    OfficeSwitches::Facts switches;  /**< The stored switches and the administrator's rules. */
    bool passwordSaved = false;      /**< A network password is saved. */
    bool circlesNamed = false;       /**< The person's circles list (or the rc's) is not empty. */
    bool nobodyOnline = false;       /**< No user is online now. */
    bool otherPasswordHeard = false; /**< Computers under another network password are confirmed. */
    bool ownPasswordHeard = false;   /**< Computers under our own saved password, not applied, are confirmed. */
    bool peersOutOfSight = false;    /**< A peer is known out of sight, or closed a link on our declaration. */
  };

  /** @brief The offer the facts call for. */
  [[nodiscard]] static Offer offer( const Facts& facts ) noexcept;
};

#endif // MM_OFFICEOFFER_H
