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

#ifndef MM_MESSAGERETENTIONBATCH_H
#define MM_MESSAGERETENTIONBATCH_H

#include "ChatMessage.h"
#include "CoreTypes.h"
#include "FileTransferRecord.h"
#include "MessageRetentionCursor.h"

#include <QHash>
#include <QList>
#include <QUuid>

/**
 * @struct MessageRetentionBatch
 * @brief What one batch of a sweep found, or did.
 */
struct MessageRetentionBatch
{
  QHash<VNumber, QList<QUuid>> expired; /**< The messages that go, or went, by chat, the oldest first. */
  QList<QUuid> startPending;            /**< The ones something pending holds from today. */
  QList<QUuid> withTransfers;           /**< Those of expired whose file has a transfer row. */
  QList<FileTransferRecord> transfers;  /**< The transfer rows that went with them, for their copies in the cache. */
  QHash<VNumber, ChatMessage> lastMessages; /**< The newest message left in each chat of expired; none for one left empty. */
  MessageRetentionCursor next;          /**< Where the next batch begins. */
  int judged{ 0 };                      /**< How many messages were looked at. */
  bool isLast{ true };                  /**< True when nothing is left to judge. */
  bool ok{ true };                      /**< False when the database failed: nothing was deleted. */

  /** @brief How many messages expired holds. */
  [[nodiscard]] qsizetype expiredCount() const
  {
    qsizetype count = 0;
    for( const QList<QUuid>& uuids : expired )
      count += uuids.size();
    return count;
  }
};

#endif // MM_MESSAGERETENTIONBATCH_H
