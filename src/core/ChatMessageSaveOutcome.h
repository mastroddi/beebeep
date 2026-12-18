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

#ifndef MM_CHATMESSAGESAVEOUTCOME_H
#define MM_CHATMESSAGESAVEOUTCOME_H

#include "CoreTypes.h"

#include <QList>
#include <QUuid>

#include <QMetaType>

/**
 * @struct ChatMessageSaveOutcome
 * @brief Result of DatabaseInterface::saveChatMessage() -- a real row id, or a deliberate deferral, never a magic value shared with either.
 *
 * Replaces a bare VNumber return specifically so "temporarily deferred for
 * lack of disk space, not really a failure" is a distinct, impossible-to-
 * ignore field rather than a reserved sentinel living in the same id space
 * as a genuine SQLite-assigned row id. A sentinel was considered and
 * rejected: ChatMessage::id() is serialized into the JSON payload and read
 * back verbatim by ConsoleServer::chatMessageToJson(), so a stray sentinel
 * ever leaking through ChatMessage::setId() would corrupt the console
 * API's own "id" field the moment a future call site forgot to
 * special-case it.
 */
struct ChatMessageSaveOutcome
{
  VNumber assignedId{ ID_INVALID }; /**< The real row id on success; ID_INVALID otherwise (whether deferred or genuinely failed). */
  bool deferred{ false };           /**< True if the message was queued in memory for a later retry rather than actually written -- never true together with a valid assignedId. */
  bool alreadyExisted{ false };     /**< True if DatabaseInterface::saveChatMessageIfAbsent() found a row (or a still-deferred copy) for this messageUuid() and left it untouched; assignedId is then the existing row's id (ID_INVALID for a deferred copy). Never true for saveChatMessage(). */
  VNumber existingSenderId{ ID_INVALID }; /**< With alreadyExisted: the sender of the row found -- a re-delivery only when it is the incoming message's. */
  VNumber existingGroupId{ ID_INVALID };  /**< With alreadyExisted: the chat of the row found, likewise. */
  bool deletedHere{ false };        /**< True if saveChatMessageIfAbsent() found that this very message was deleted here: nothing was written, and its sender only misses our receipt. Never true together with alreadyExisted or a valid assignedId. */
  QList<QUuid> evictedFromHold;     /**< The messages this save pushed out of the low-disk hold (DatabaseMain): an incoming one comes back when its sender sends it again (no receipt went), one of the user's own is lost. */
  bool ownEvictedFromHold{ false }; /**< True when one of evictedFromHold is the user's own: the hold's own bound was passed. */
};

Q_DECLARE_METATYPE( ChatMessageSaveOutcome )

#endif // MM_CHATMESSAGESAVEOUTCOME_H
