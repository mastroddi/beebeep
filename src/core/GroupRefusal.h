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



#ifndef MM_GROUPREFUSAL_H
#define MM_GROUPREFUSAL_H

#include <QtGlobal>

/**
 * @brief Why one of Core's group commands refused: addUserToGroup(), inviteToGroup(), removeUserFromGroup(), setGroupAdmin(), claimGroupAdmin().
 *
 * **The one actual reason, from the one place that decides**: each
 * command checks in a fixed order and names the first check that
 * failed, so a caller -- the console's reply, a screen -- says why
 * without repeating Core's rules or reading its log. GroupRefusalWords
 * gives each value its word (the console's `code`) and its text.
 * **Explicit values, append-only**: the word travels, the number never
 * does, but the numbering stays stable for whoever stores one.
 * NumGroupRefusals bounds a walk.
 */
enum class GroupRefusal : quint8
{
  None = 0,               /**< Not refused. */
  GroupNotFound = 1,      /**< No group with that id, or not a CustomGroup. */
  NotAnAdmin = 2,         /**< The local user is not an admin of the group. */
  UserNotFound = 3,       /**< No user with that id. */
  NotAContact = 4,        /**< Not one of the local user's Contacts (Core::isAddableToGroup()). */
  AlreadyAMember = 5,     /**< The user is already a member. */
  NotAMember = 6,         /**< The user named (for a claim, the local user) is not a member. */
  LocalUser = 7,          /**< The local user's own id: leaving is leaveGroup()'s, and an invitation to oneself means nothing. */
  LegacyPeer = 8,         /**< A 5.x peer cannot accept an invitation: it is added instead. */
  TextTooLong = 9,        /**< The invitation's text is over the chat text's limit. */
  AlreadyInThatState = 10, /**< The user already is (or is not) an admin, as asked. */
  HasAnAdmin = 11,        /**< The group has an admin: a claim is only for an adminless group. */
  GroupFull = 12,         /**< The group has GroupPayload::c_maxMembers members: every reader refuses a longer list. */
  NoCircleWithAMember = 13, /**< The user shares none of the admin's circles with a member (Core::groupSightBlockerOf()). */
  Blocked = 14,           /**< The local user blocked that user: never added nor invited, Contact or not (Core::isAddableToGroup()). */
  NumGroupRefusals
};

#endif // MM_GROUPREFUSAL_H
