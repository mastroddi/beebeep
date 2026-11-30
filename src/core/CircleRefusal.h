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

#ifndef MM_CIRCLEREFUSAL_H
#define MM_CIRCLEREFUSAL_H

/**
 * @brief Why a circle name, adding it to a list, or changing the local circles was refused -- local only, never serialized.
 *
 * **A reason, never a bool**: whoever typed the name is told what to
 * change (the settings field shows it as it is typed, the console
 * answers with it, the rc reader logs it).
 */
enum class CircleRefusal
{
  None,
  Empty,               /**< Nothing visible left once cleaned. */
  TooLong,             /**< Over CircleName::c_maxLength visible characters. */
  TooManyBytes,        /**< Within the visible characters, over CircleName::c_maxUtf8Bytes: endless combining marks. */
  CharacterNotAllowed, /**< A character out of the allowed ones, an emoji or a comma; CircleName::refusedCharacter() says which. */
  NoLetterOrDigit,     /**< Only symbols: a circle's name holds at least one letter or digit. */
  AlreadyListed,       /**< The list holds a name with the same comparison key. */
  ListFull,            /**< The list's wire form would pass CircleList::c_maxWireBytes. */
  Locked,              /**< The value is set by the administrator's rc and cannot be changed here. */
  NumCircleRefusals    /**< Sentinel one past the last reason -- iteration only, never a reason. */
};

#endif // MM_CIRCLEREFUSAL_H
