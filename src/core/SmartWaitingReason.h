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

#ifndef MM_SMARTWAITINGREASON_H
#define MM_SMARTWAITINGREASON_H

#include "WaitingReason.h"

/**
 * @brief Says why an own message still waits for one recipient, from the facts Core holds about the network and the recipient.
 *
 * **Our own side first**: with no usable network, or nobody answering on
 * it, every recipient waits for the same reason, and naming the
 * recipient's state would point the person at the wrong computer. Then
 * a key change the person has not confirmed -- the copy waits for them,
 * whatever the network does -- then sight -- a contact who shares no circle with us is not merely offline,
 * and nothing on their side will change it -- then the recipient's own
 * state, where reachable through a relay counts as reachable: the copy
 * is on its way.
 */
class SmartWaitingReason
{
public:
  /** @brief The facts one judgement reads; Core fills them, nothing here asks for more. */
  struct Facts
  {
    bool networkDown{ false };     /**< No usable network, the network not started, or connection problems on it. */
    bool keyChangeUnconfirmed{ false }; /**< The recipient's key was replaced and the person has not confirmed it: the copy is held here. */
    bool outOfSight{ false };      /**< Known out of sight: fresh facts say we share no circle. */
    bool online{ false };          /**< A direct link is up. */
    bool reachedByRelay{ false };  /**< Not linked, but a relay reaches the recipient now. */
  };

  /** @brief The reason the person reads, for one recipient. */
  [[nodiscard]] static WaitingReason judge( const Facts& facts ) noexcept;
};

#endif // MM_SMARTWAITINGREASON_H
