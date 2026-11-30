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

#ifndef MM_DATABASEWRITE_H
#define MM_DATABASEWRITE_H

#include "ThreadHandOff.h"

#include <functional>

class DatabaseInterface;

/**
 * @struct DatabaseWrite
 * @brief One write queued in DatabaseTaskRunner's lane: what it writes, and what is told once it is committed.
 *
 * **The outcome waits for the commit**: write() runs inside the drain's
 * transaction, afterCommit() only once that transaction is committed (or
 * failed), so nothing -- a DeliveryAck, a read receipt -- leaves for a
 * write that is not durable yet.
 */
struct DatabaseWrite
{
  /** Runs on the database thread, inside the drain's transaction. */
  std::function<void( DatabaseInterface* )> write;

  /** Optional; runs on the database thread after the commit, told whether the transaction is durable (false: rolled back, none of its writes happened). */
  std::function<void( bool committed )> afterCommit;
  /** Released by the posting thread once the write is queued, acquired on the database thread before it runs. */
  ThreadHandOff::Mark queued;
};

#endif // MM_DATABASEWRITE_H
