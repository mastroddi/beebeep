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
#ifndef MM_MANUALDIALTARGET_H
#define MM_MANUALDIALTARGET_H

#include "CoreTypes.h"

/**
 * @brief What Core says of the address a manual dial follows: who is reached through a relay there and through which hop, whether it is on one of our networks, and whether it is blocked.
 *
 * CoreClient::askManualDialTarget()'s answer, for ManualConnectController.
 * A plain data holder.
 */
struct ManualDialTarget
{
  VNumber relayedUserId{ ID_INVALID }; /**< Core::relayedUserAt(): ID_INVALID when nobody is reached through a relay at that address. */
  VNumber relayHopId{ ID_INVALID };    /**< Core::relayHopFor( relayedUserId ): the hop a message to it takes now. */
  bool onOwnNetwork{ false };          /**< The address is in the subnet of one of the networks we joined. */

  bool blocked{ false };               /**< Core::isNetworkAddressBlocked(): a name may lead to a blocked address, and then nothing is dialed. */

  [[nodiscard]] bool operator==( const ManualDialTarget& other ) const = default;
};

#endif // MM_MANUALDIALTARGET_H
