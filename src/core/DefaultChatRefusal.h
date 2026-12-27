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


#ifndef MM_DEFAULTCHATREFUSAL_H
#define MM_DEFAULTCHATREFUSAL_H

/**
 * @enum DefaultChatRefusal
 * @brief Why the latest message to the room of whoever is online now was refused -- local only, never serialized.
 *
 * Core records it at every send or forward to the room, so the console
 * answers with the cause's own code and a screen with its own words,
 * instead of guessing from a state read afterwards.
 */
enum class DefaultChatRefusal
{
  None,           /**< Not refused for a reason of the room's own (the text may still have been empty, or the chat unknown). */
  TooManyPeople,  /**< Over the cap: too many people online in the room (SmartDefaultChatCap). */
  TooLong,        /**< Over what a message to the room may hold now, in UTF-8 bytes (Core::maxDefaultChatTextBytes()). */
  TooFast,        /**< Over the sender's pace (SmartDefaultChatPace). */
  NobodyOnline,   /**< Nobody in the room to receive it right now (Core::defaultChatReach() is 0). */
  TextOnly,       /**< Not a text the room takes: code, which reads as a block and may go as a file -- the room is one short line at a time. */
  ReceiveOnly     /**< The administrator's rc lets this installation only receive in the room (Core::mayBeepSend()). */
};

#endif // MM_DEFAULTCHATREFUSAL_H
