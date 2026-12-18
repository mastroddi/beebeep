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

#ifndef MM_MESSAGERETENTIONSWEEP_H
#define MM_MESSAGERETENTIONSWEEP_H

#include "CoreTypes.h"
#include "MessageRetention.h"

#include <QHash>
#include <QSet>
#include <QUuid>

/**
 * @struct MessageRetentionSweep
 * @brief What the database is told to find the messages due: each chat's date, and what it cannot read by itself.
 *
 * Built by Core for every batch, never once for a whole sweep: a message
 * pinned, or a rule changed, while a long sweep runs counts from the next
 * batch.
 */
struct MessageRetentionSweep
{
  qint64 dueBeforeMsecs{ MessageRetention::c_nothingDue };  /**< The general rule's date (MessageRetention::dueBeforeMsecs()). */
  QHash<VNumber, qint64> dueBeforeMsecsByChatId;            /**< The date of each chat with a rule of its own. */
  bool onlyListedChats{ false };                            /**< True to judge the chats of dueBeforeMsecsByChatId alone: the count for one chat. */
  QSet<QUuid> pinnedMessageUuids;                           /**< The pinned messages, which no table says. */
  qint64 nowMsecs{ 0 };                                     /**< The present time: an invitation expired by now holds nothing. */
  int todayActiveDay{ 0 };                                  /**< Today's active day. */
  int pendingTermActiveDays{ 0 };                           /**< How many active days something pending holds a message; 0 for ever. */

  /** @brief The date that makes the messages of a chat due. */
  [[nodiscard]] qint64 dueBeforeOf( VNumber chat_id ) const
  {
    return dueBeforeMsecsByChatId.value( chat_id, onlyListedChats ? MessageRetention::c_nothingDue : dueBeforeMsecs );
  }

  /** @brief True when no chat has a message due: nothing to ask the database. */
  [[nodiscard]] bool isEmpty() const
  {
    if( !onlyListedChats && dueBeforeMsecs != MessageRetention::c_nothingDue )
      return false;
    for( const qint64 due_before : dueBeforeMsecsByChatId )
    {
      if( due_before != MessageRetention::c_nothingDue )
        return false;
    }
    return true;
  }
};

#endif // MM_MESSAGERETENTIONSWEEP_H
