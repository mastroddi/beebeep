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

#ifndef MM_CHATARCHIVERULES_H
#define MM_CHATARCHIVERULES_H

#include "CoreTypes.h"
#include "User.h"

/**
 * @namespace ChatArchiveRules
 * @brief What puts a chat under "Archive": the one rule, for Core and for the interface reading Core's published state.
 */
namespace ChatArchiveRules
{

/**
 * @brief Whether chat_id is under "Archive": archived by hand, or a private chat whose peer is hidden.
 * @param archived_by_hand Whether the local user archived chat_id.
 * @param chat_id The chat.
 * @param peer The user whose id chat_id is, invalid for a group's chat.
 */
[[nodiscard]] inline bool isArchived( bool archived_by_hand, VNumber chat_id, const User& peer )
{
  if( archived_by_hand )
    return true;
  if( chat_id == ID_INVALID || chat_id == ID_LOCAL_USER || chat_id == ID_DEFAULT_CHAT )
    return false;
  return peer.isHidden(); // a group's id finds no user
}

} // namespace ChatArchiveRules

#endif // MM_CHATARCHIVERULES_H
