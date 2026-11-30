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

#include "DatabaseSavepoint.h"
#include "Log.h"

#include <QSqlError>
#include <QSqlQuery>

DatabaseSavepoint::DatabaseSavepoint( const QString& connection_name, const QString& name )
 : m_connectionName( connection_name ),
   m_name( name )
{
  m_open = exec( QStringLiteral( "SAVEPOINT %1;" ).arg( m_name ) );
}

DatabaseSavepoint::~DatabaseSavepoint()
{
  if( !m_open )
    return;

  // ROLLBACK TO undoes the scope's writes but leaves the savepoint on the
  // stack; the RELEASE after it removes it (and ends the transaction it
  // started, if it started one).
  exec( QStringLiteral( "ROLLBACK TO %1;" ).arg( m_name ) );
  exec( QStringLiteral( "RELEASE %1;" ).arg( m_name ) );
}

bool DatabaseSavepoint::isOpen() const noexcept
{
  return m_open;
}

bool DatabaseSavepoint::release()
{
  if( !m_open )
    return false;

  if( !exec( QStringLiteral( "RELEASE %1;" ).arg( m_name ) ) )
    return false; // still open: the destructor rolls it back

  m_open = false;
  return true;
}

bool DatabaseSavepoint::exec( const QString& sql ) const
{
  QSqlDatabase db = QSqlDatabase::database( m_connectionName, false );
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseSavepoint cannot run" << sql << "on a closed database";
    return false;
  }

  QSqlQuery query( db );
  if( !query.exec( sql ) )
  {
    qCWarning( lcDatabase ) << "DatabaseSavepoint failed to run" << sql << ":" << query.lastError().text();
    return false;
  }
  return true;
}
