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


#ifndef MM_ADDEDADDRESSROW_H
#define MM_ADDEDADDRESSROW_H

#include "CoreTypes.h"
#include "HostToContact.h"

/**
 * @struct AddedAddressRow
 * @brief One row of "Added addresses": who is looked for, who wrote it, and who answers there now.
 *
 * **Only people the Users list would show, and only reached directly**: a
 * blocked or hidden user is neither counted nor named, and one reached
 * through a relay or Bluetooth does not answer at that address.
 */
struct AddedAddressRow
{
  /** @brief Who wrote it. Only Added can be removed here. */
  enum class Origin
  {
    Added,        /**< The person, on the page. */
    HostsFile,    /**< A line of the user's beehosts.ini. */
    Administrator /**< A line of the administrator's. */
  };

  /** @brief What is said of it. */
  enum class State
  {
    Online,       /**< A computer: userId is connected from there. */
    NotOnline,    /**< A computer: userId was reached there before, and is not now. */
    NoAnswer,     /**< A computer nobody answered from yet. */
    NameNotFound, /**< A computer's name the last lookup did not find. */
    Network,      /**< A network: onlineUsers are online in it. */
    NotSearched,  /**< A network the administrator does not let us ask. */
    Blocked       /**< A computer whose address, or what its name was last found at, is blocked: nothing is dialed. */
  };

  HostToContact host;
  Origin origin{ Origin::Added };
  State state{ State::NoAnswer };
  VNumber userId{ ID_INVALID }; /**< With Online and NotOnline. */
  int onlineUsers{ 0 };         /**< With Network. */

  /** @brief origin's word for the console and the interface ("hostsFile"). */
  [[nodiscard]] static QString originName( Origin origin );

  /** @brief state's word for the console and the interface ("notOnline"). */
  [[nodiscard]] static QString stateName( State state );
};

#endif // MM_ADDEDADDRESSROW_H
