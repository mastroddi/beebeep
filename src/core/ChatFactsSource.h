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

#ifndef MM_CHATFACTSSOURCE_H
#define MM_CHATFACTSSOURCE_H

#include "CoreTypes.h"
#include "Group.h"
#include "User.h"
#include "UserList.h"

/**
 * @class ChatFactsSource
 * @brief What the rules of a chat read beyond the message: the local user, a user, a group by id, the remote users, and who is a 5.x peer.
 *
 * A poll's electorate, its count and the senders a search finds are the
 * same whoever asks; where the people come from is not. CoreChatFactsSource
 * reads Core itself, for Core's own judgments; CoreStateChatFactsSource
 * reads the published state, for the interface's menus and cards.
 */
class ChatFactsSource
{
public:
  virtual ~ChatFactsSource() = default;

  /** @brief The local user. */
  [[nodiscard]] virtual User localUser() const = 0;

  /** @brief The remote user user_id names, or an invalid User. */
  [[nodiscard]] virtual User findUser( VNumber user_id ) const = 0;

  /** @brief The group group_id names, or an invalid Group. */
  [[nodiscard]] virtual Group findGroup( VNumber group_id ) const = 0;

  /** @brief Every remote user known here. */
  [[nodiscard]] virtual UserList remoteUsers() const = 0;

  /** @brief Whether user_id is a BeeBEEP 5.x peer, met through the bridge; always false in a build without it. */
  [[nodiscard]] virtual bool isLegacyPeer( VNumber user_id ) const = 0;
};

#endif // MM_CHATFACTSSOURCE_H
