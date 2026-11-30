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

#ifndef MM_CHATMESSAGEREADMARK_H
#define MM_CHATMESSAGEREADMARK_H

#include "CoreTypes.h"

#include <QMetaType>
#include <QUuid>

/**
 * @struct ChatMessageReadMark
 * @brief One received message the local user just marked read: what the database answers a marking with, never the message itself.
 *
 * Enough to tell the sender (a read receipt names the message) and to
 * patch whatever shows it; nothing of the encrypted content is read.
 */
struct ChatMessageReadMark
{
  QUuid messageUuid;
  VNumber senderId{ ID_INVALID };
  VNumber groupId{ ID_INVALID };
  bool mentionsMe{ false }; // it called the local user: one unread mention fewer (ChatMessage::mentionsMe())
  bool writtenHere{ false }; // this device wrote it with another user as its sender: no read receipt names it (ChatMessage::isWrittenHere())
};

Q_DECLARE_METATYPE( ChatMessageReadMark )

#endif // MM_CHATMESSAGEREADMARK_H
