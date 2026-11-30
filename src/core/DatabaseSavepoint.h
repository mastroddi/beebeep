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

#ifndef MM_DATABASESAVEPOINT_H
#define MM_DATABASESAVEPOINT_H

#include <QSqlDatabase>
#include <QString>

/**
 * @class DatabaseSavepoint
 * @brief One SQLite `SAVEPOINT` held for a scope: released by release(), rolled back by the destructor otherwise.
 *
 * Wraps every write of a database class that takes more than one statement
 * (a message row and its child rows), so the statements land together or
 * not at all.
 *
 * **Deliberately a savepoint, not `BEGIN`/`COMMIT`**: a savepoint opened
 * outside any transaction starts one and its release commits it, exactly
 * like `BEGIN`/`COMMIT`; opened inside a transaction -- a batch of writes
 * committed together -- it nests, where a second `BEGIN` would fail. The
 * same write therefore works alone and inside a batch, unchanged.
 *
 * Holds the connection's name, never the QSqlDatabase itself (Qt's rule for
 * connections used across a thread's life); used on the database thread only.
 */
class DatabaseSavepoint
{
public:
  /**
   * @brief Opens the savepoint on the named connection.
   * @param connection_name The QSqlDatabase connection to work on.
   * @param name The savepoint's name, a plain SQL identifier.
   */
  DatabaseSavepoint( const QString& connection_name, const QString& name );

  /** @brief Rolls the savepoint back and releases it, unless release() already ended it. */
  ~DatabaseSavepoint();

  DatabaseSavepoint( const DatabaseSavepoint& ) = delete;
  DatabaseSavepoint& operator=( const DatabaseSavepoint& ) = delete;
  DatabaseSavepoint( DatabaseSavepoint&& ) = delete;
  DatabaseSavepoint& operator=( DatabaseSavepoint&& ) = delete;

  /** @brief True when the `SAVEPOINT` statement succeeded: the scope's writes are guarded. */
  [[nodiscard]] bool isOpen() const noexcept;

  /**
   * @brief Releases the savepoint: its writes are kept (and committed, when no outer transaction holds them).
   * @return False when it was not open or `RELEASE` failed -- the writes are then rolled back.
   */
  [[nodiscard]] bool release();

private:
  /** @brief Runs one statement on the connection, logging a failure. */
  bool exec( const QString& sql ) const;

  QString m_connectionName;
  QString m_name;
  bool m_open = false;
};

#endif // MM_DATABASESAVEPOINT_H
