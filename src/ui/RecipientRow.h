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

#ifndef MM_RECIPIENTROW_H
#define MM_RECIPIENTROW_H

#include "CoreTypes.h"

#include <QString>

/**
 * @brief One row of RecipientListModel: a chat, a group or a person with no chat yet.
 *
 * **Deliberately bare camelCase fields**: a plain data holder.
 */
struct RecipientRow
{
  QString kind;              /**< "chat", "group" or "contact". */
  VNumber chatId{ ID_INVALID }; /**< What a send takes: a private chat's id is the peer's user id. */
  QString title;
  QString colorHex;
  qint64 avatarVersion{ 0 };
  bool online{ false };
  QString section;           /**< "chats" or "contacts". */
  bool ownName{ true };      /**< A contact's TextRules::isOwnName(): one without sorts after the named ones. */

  bool operator==( const RecipientRow& ) const = default;
};

#endif // MM_RECIPIENTROW_H
