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

#ifndef MM_DATABASEFLUSHRESULT_H
#define MM_DATABASEFLUSHRESULT_H

#include "ChatMessage.h"

#include <QList>
#include <QMetaType>

/**
 * @struct DatabaseFlushResult
 * @brief Outcome of one DatabaseInterface::reevaluateDiskSpaceAndFlushPendingWrites() pass.
 *
 * Carries full ChatMessage objects, not bare uuids, so ServiceHost/Core
 * never need a second database round trip to act on what just got
 * flushed -- a pending message may have picked up further state (e.g.
 * marked Read by the local user) while still only in memory, and only the
 * full object preserves that.
 */
struct DatabaseFlushResult
{
  bool justEnteredDegradedMode{ false };    /**< True only on the exact sweep that first crosses below the write-availability floor. */
  bool justRecovered{ false };              /**< True only on the exact sweep that first climbs back above the (higher, hysteresis) recovery floor. */
  bool writesHeld{ false };                 /**< True while writes are held in memory after this pass -- the state, however it was entered (a write reaching the floor first turns it on with no transition for the sweep to see). */
  QList<ChatMessage> flushedChatMessages;   /**< Every chat message actually written to disk during this pass; empty most of the time. */
};

Q_DECLARE_METATYPE( DatabaseFlushResult )

#endif // MM_DATABASEFLUSHRESULT_H
