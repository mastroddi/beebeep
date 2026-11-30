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



#include "DeleteMeasure.h"
#include "DatabaseConnection.h"

#include <algorithm>

DeleteMeasure::DeleteMeasure( DatabaseConnection* connection, DeleteTaskLog* log, DeleteTaskLog::Kind kind )
 : mp_connection( connection ),
   mp_log( log ),
   m_kind( kind )
{
  m_clock.start();
  if( mp_connection != nullptr && mp_log != nullptr )
  {
    m_walBeforeBytes = mp_connection->walFileSize();
    m_freePagesBefore = std::max<qint64>( 0, mp_connection->readFreePages() );
  }
}

DeleteMeasure::DeleteMeasure( DeleteMeasure&& other ) noexcept
 : mp_connection( other.mp_connection ),
   mp_log( other.mp_log ),
   m_kind( other.m_kind ),
   m_clock( other.m_clock ),
   m_walBeforeBytes( other.m_walBeforeBytes ),
   m_freePagesBefore( other.m_freePagesBefore )
{
  other.mp_connection = nullptr;
  other.mp_log = nullptr;
}

qint64 DeleteMeasure::finish( qint64 rows )
{
  if( mp_connection == nullptr )
    return -1;
  DatabaseConnection* connection = mp_connection;
  mp_connection = nullptr; // finished once
  if( mp_log == nullptr )
    return connection->reclaimFreedPages( 0 );

  DeleteTaskLog::Measured measured;
  measured.kind = m_kind;
  measured.rows = rows;
  measured.secureDelete = connection->secureDelete();
  measured.walBeforeBytes = m_walBeforeBytes;
  measured.walPeakBytes = connection->walFileSize();
  measured.pagesFreed = std::max<qint64>( 0, connection->readFreePages() - m_freePagesBefore );
  const qint64 left = connection->reclaimFreedPages( 0 );
  measured.walAfterBytes = connection->walFileSize();
  measured.msecs = m_clock.elapsed();
  mp_log->note( measured );
  return left;
}
