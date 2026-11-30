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

#ifndef MM_CHATHISTORYSEARCHINPUT_H
#define MM_CHATHISTORYSEARCHINPUT_H

#include "ChatTextSearch.h"
#include "CoreTypes.h"
#include "ThreadHandOff.h"
#include "VNumberSet.h"

#include <QByteArray>
#include <QString>

/**
 * @struct ChatHistorySearchInput
 * @brief Everything a ChatHistorySearch needs, as a plain value copied into the job that runs it.
 *
 * **Deliberately the password, never a derived key nor a cipher**: the
 * job keys a cipher of its own on its own thread, so no key material is
 * shared between threads.
 */
struct ChatHistorySearchInput
{
  /**
   * Rows read between two batches of matches. **Chosen for the slowest
   * device**: about 320 000 rows a second were measured on a recent
   * desktop (Release), so 5000 rows are 16 ms there and still 50-100 ms on
   * a machine several times slower -- the counter grows smoothly
   * everywhere without a result per row.
   */
  static constexpr int c_searchBatchRows = 5000;

  /** The database file the job opens read-only. */
  QString databasePath;
  /** The password the file was opened with, as DatabaseMain::open() took it: an empty one reads nothing. */
  QByteArray password;
  /** The chat whose history is read (the messages' group_id). */
  VNumber chatId{ ID_INVALID };
  /** What is looked for. */
  ChatTextSearch search;
  /** The senders whose name matches: their messages count without being read. */
  VNumberSet senderIds;
  /** The oldest row already searched elsewhere: the read starts just older than it; ID_INVALID for the newest. */
  VNumber beforeMessageId{ ID_INVALID };
  /** Rows read between two batches. */
  int batchRows{ c_searchBatchRows };
  /** Released after each batch is added to the promise: the reader acquires it before reading one (HandedFutureWatcher::handed()). */
  ThreadHandOff::Mark resultsHanded;
};

#endif // MM_CHATHISTORYSEARCHINPUT_H
