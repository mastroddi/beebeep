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

#ifndef MM_UNREADCOUNTS_H
#define MM_UNREADCOUNTS_H

#include "CoreTypes.h"

#include <QHash>
#include <QMetaType>

/**
 * @struct UnreadCounts
 * @brief Per chat, the received messages not read yet, and how many of them call the local user.
 *
 * What DatabaseInterface::loadUnreadMessageCounts() answers in one query
 * over the unread rows, and Core::loadUnreadCounts() seeds its two resident
 * counts from. A chat with none is absent, never stored as a 0.
 */
struct UnreadCounts
{
  QHash<VNumber, int> messages;
  QHash<VNumber, int> mentions; // those of them that mention the local user (ChatMessage::mentionsMe())
};

Q_DECLARE_METATYPE( UnreadCounts )

#endif // MM_UNREADCOUNTS_H
