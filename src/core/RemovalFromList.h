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

#ifndef MM_REMOVALFROMLIST_H
#define MM_REMOVALFROMLIST_H

/**
 * @brief What taking a person off the lists did, or why it was refused -- local only, never serialized.
 *
 * **One enum for the outcome and the refusal**: Hidden and Erased are the
 * two ways a person leaves (kept for their traces, or gone with nothing
 * left), every other value a reason nothing happened; the console answers
 * with each one's word.
 */
enum class RemovalFromList
{
  Hidden,        /**< Kept for their traces: the row hidden until they come back, their chat under Archive while it has messages. */
  Erased,        /**< Nothing named them: the row erased. */
  UnknownUser,   /**< No such user, or its row could not be removed. */
  LocalUser,     /**< The local user: never off its own list. */
  DefaultChat,   /**< The default chat (BEEP), not a person. */
  AlreadyHidden, /**< Hidden already: shown again only when they come back. */
  UserOnline,    /**< Online now, linked or through a relay: hidden, they would be back within seconds, or write unseen. */
  Blocked,       /**< Blocked: the Blocked list keeps them, so the block stays undoable. */
  NumRemovalsFromList /**< Sentinel one past the last value -- iteration only, never an outcome. */
};

#endif // MM_REMOVALFROMLIST_H
