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

#ifndef MM_CHATHISTORYSEARCH_H
#define MM_CHATHISTORYSEARCH_H

#include "ChatHistorySearchInput.h"

class ChatFactsSource;
#include "DatabaseCipher.h"
#include "DatabaseConnection.h"

#include <QList>
#include <QPromise>
#include <QUuid>

class ChatMessage;

/**
 * @class ChatHistorySearch
 * @brief Reads one chat's history from the database file, newest first, and reports the messages a search finds, in batches.
 *
 * What a job in Qt's thread pool runs, start to end (search() is its
 * entry point): it opens the file read-only on its own connection, keys a
 * cipher of its own, reads the chat's rows older than the cursor by the
 * conversation's order (time, then id), and adds to the promise, every
 * batchRows rows read and when the rows run out, the uuids found -- newest
 * first, a batch without a match never sent. A cancel of the promise is
 * seen at every row; the connection is closed on every way out.
 *
 * **Deliberately not a member of DatabaseMain**: that class lives on the
 * database thread with its connection and its cipher; this one runs on
 * whichever pool thread Qt gives it, so it owns both of its own instead
 * of sharing (and locking) the writer's.
 *
 * **One statement per batch, resumed just older than the last row read**:
 * between batches the read holds no lock. In WAL mode a read never holds
 * the database thread's writes up anyway; under the rollback journal of a
 * network volume (DatabaseConnection::journalFor()) a write waits for the
 * batch being read, never for the whole history. Each batch sees the file
 * as it was when that batch began; a message arriving meanwhile is newer
 * than the cursor and never read.
 *
 * **Not seen**: a message DatabaseMain holds in memory for lack of disk
 * space is not in the file yet; it is among the newest by construction,
 * which the caller already holds and searched itself.
 */
class ChatHistorySearch
{
public:
  /** @brief Prepares a search; nothing is opened before run(). */
  explicit ChatHistorySearch( const ChatHistorySearchInput& input );

  ChatHistorySearch( const ChatHistorySearch& ) = delete;
  ChatHistorySearch& operator=( const ChatHistorySearch& ) = delete;
  ChatHistorySearch( ChatHistorySearch&& ) = delete;
  ChatHistorySearch& operator=( ChatHistorySearch&& ) = delete;

  /**
   * @brief The job's entry point for QtConcurrent::run(): builds a search from input and runs it.
   * @param promise Receives one result per batch of matches.
   * @param input What to search, copied into the job.
   */
  static void search( QPromise<QList<QUuid>>& promise, const ChatHistorySearchInput& input );

  /**
   * @brief Reads the history and adds the matches to promise, batch by batch.
   *
   * Finishes with nothing added when the search is not valid, the file
   * is missing or cannot be read, the password does not open it, or the
   * cursor is not a message of the chat -- each logged.
   */
  void run( QPromise<QList<QUuid>>& promise );

  /** @brief The rows read by the last run(), the cancelled or failed ones included. */
  [[nodiscard]] inline qint64 rowsRead() const noexcept;

  /**
   * @brief Whether a message is found: not deleted for everyone, and its sender among sender_ids or its text or file name holding the search.
   *
   * The one rule for the history read here and for the rows a caller
   * already holds. **A voice note's file name is never searched**: a name
   * BeeBEEP made up, the same for every recording.
   */
  [[nodiscard]] static bool matches( const ChatMessage& message, const ChatTextSearch& search, const VNumberSet& sender_ids );

  /**
   * @brief The users whose name a search inside chat_id finds: their messages match whatever their text.
   *
   * Empty for a private chat (one name, the peer's, known to the person
   * already); for a group and BEEP, every user known here -- the local one
   * included, and a former member, whose old messages are still there --
   * whose display name, the name a bubble shows, the search matches.
   */
  [[nodiscard]] static VNumberSet senderIds( VNumber chat_id, const ChatTextSearch& search, const ChatFactsSource& facts );

private:
  /** @brief Runs the read on the open connection; its queries are gone when it returns, so the connection can close. */
  void scan( QPromise<QList<QUuid>>& promise );

  /** @brief Decrypts one stored payload and asks matches() about it; false for a payload that does not decrypt. */
  [[nodiscard]] bool payloadMatches( const QByteArray& encrypted_payload, const DatabaseSealContext& context ) const;

  ChatHistorySearchInput m_input;
  DatabaseConnection m_connection;
  DatabaseCipher m_cipher;
  qint64 m_rowsRead{ 0 };
};

inline qint64 ChatHistorySearch::rowsRead() const noexcept { return m_rowsRead; }

#endif // MM_CHATHISTORYSEARCH_H
