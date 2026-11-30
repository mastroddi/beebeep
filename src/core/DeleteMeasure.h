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


#ifndef MM_DELETEMEASURE_H
#define MM_DELETEMEASURE_H

#include "DeleteTaskLog.h"

#include <QElapsedTimer>

class DatabaseConnection;

/**
 * @class DeleteMeasure
 * @brief One delete task measured, from before its statement to its own pass: what DeleteTaskLog is told.
 *
 * Made by DatabaseConnection::beginDelete() before the statement, which
 * reads the WAL file's size (a stat) and `PRAGMA freelist_count`; finish()
 * after it reads both again -- the WAL's peak, the pages freed -- runs
 * the task's own pass (DatabaseConnection::reclaimFreedPages( 0 ), the
 * switch's checkpoint with it), stats the WAL once more and tells the
 * log. **Nothing dearer than a stat and a pragma**: it runs on every
 * delete, one message's included. A measure never finished (the
 * statement failed) tells nothing. With no log (a connection no runner
 * owns) finish() only runs the pass.
 */
class DeleteMeasure
{
public:
  /**
   * @brief Starts measuring now.
   * @param connection The file the delete runs on; may be null (nothing measured, nothing run).
   * @param log Told at finish(); may be null.
   * @param kind What the task deletes.
   */
  DeleteMeasure( DatabaseConnection* connection, DeleteTaskLog* log, DeleteTaskLog::Kind kind );

  DeleteMeasure( const DeleteMeasure& ) = delete;
  DeleteMeasure& operator=( const DeleteMeasure& ) = delete;
  DeleteMeasure( DeleteMeasure&& other ) noexcept;
  DeleteMeasure& operator=( DeleteMeasure&& ) = delete;
  ~DeleteMeasure() = default;

  /**
   * @brief The statement is done: measures, runs the task's own pass, tells the log.
   * @param rows What the task removed, in its kind's unit.
   * @return The pass's answer: the pages still on the freelist, -1 on failure.
   */
  qint64 finish( qint64 rows );

private:
  DatabaseConnection* mp_connection;
  DeleteTaskLog* mp_log;
  DeleteTaskLog::Kind m_kind;
  QElapsedTimer m_clock;
  qint64 m_walBeforeBytes{ 0 };
  qint64 m_freePagesBefore{ 0 };
};

#endif // MM_DELETEMEASURE_H
