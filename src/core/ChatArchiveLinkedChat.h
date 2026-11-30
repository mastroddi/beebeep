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

#ifndef MM_CHATARCHIVELINKEDCHAT_H
#define MM_CHATARCHIVELINKEDCHAT_H

#include "ChatArchive.h"
#include "CoreTypes.h"
#include "Group.h"
#include "User.h"

/**
 * @brief The chat here an archive is linked to, resolved now: one rule for the interface and the console.
 *
 * An archive names its chat by the user's or group's uuid, never by a
 * VNumber (a VNumber is minted per run of this installation); the chat's
 * id is looked up each time it is needed, so a user or group deleted later
 * simply leaves the archive unlinked.
 */
namespace ChatArchiveLinkedChat
{

/**
 * @brief The rule, over whatever finds a user and a group by uuid: Core's managers, or the state Core published.
 * @param archive The archive whose chat is wanted; it names its user or group by uuid.
 * @param users Has `User findUserByUuid( const QUuid& ) const` (UserManager, CoreStateUsers).
 * @param groups Has `Group findGroupByUuid( const QUuid& ) const` (GroupManager, CoreStateUsers).
 * @return The linked chat's id: ID_DEFAULT_CHAT for the chat with everyone,
 * the user's id for a private chat, the group's id; ID_INVALID when the
 * archive is linked to nothing or its user or group is not known here.
 */
template<typename Users, typename Groups>
[[nodiscard]] VNumber chatId( const ChatArchive& archive, const Users& users, const Groups& groups )
{
  switch( archive.linkKind )
  {
  case ChatArchive::LinkKind::Everyone:
    return ID_DEFAULT_CHAT;
  case ChatArchive::LinkKind::User:
  {
    // A private chat's id is its user's.
    const User user = users.findUserByUuid( archive.linkedUuid );
    return user.isValid() && !user.isLocal() ? user.id() : ID_INVALID;
  }
  case ChatArchive::LinkKind::Group:
  {
    const Group group = groups.findGroupByUuid( archive.linkedUuid );
    return group.isValid() ? group.id() : ID_INVALID;
  }
  case ChatArchive::LinkKind::None:
  case ChatArchive::LinkKind::NumLinkKinds:
    break;
  }
  return ID_INVALID;
}

} // namespace ChatArchiveLinkedChat

#endif // MM_CHATARCHIVELINKEDCHAT_H
