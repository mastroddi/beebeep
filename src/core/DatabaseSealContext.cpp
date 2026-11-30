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

#include "DatabaseSealContext.h"

#include <QtEndian>

namespace
{

/** Wire constant of the stored format: the label, bound with its terminating NUL (passed with sizeof). */
constexpr char c_label[] = "beebeep-db-ctx";

} // anonymous namespace

DatabaseSealContext::DatabaseSealContext( QLatin1StringView table, QLatin1StringView column )
  : m_bytes( c_label, sizeof( c_label ) )
{
  m_bytes.append( static_cast<char>( c_format ) );
  appendField( QByteArray( table.data(), table.size() ) );
  appendField( QByteArray( column.data(), column.size() ) );
}

DatabaseSealContext DatabaseSealContext::forMessage( const QUuid& message_uuid, VNumber group_id, VNumber sender_id, qint64 timestamp_msecs )
{
  DatabaseSealContext context( QLatin1StringView( "messages" ), QLatin1StringView( "payload" ) );
  context.add( message_uuid ).add( static_cast<qint64>( group_id ) ).add( static_cast<qint64>( sender_id ) ).add( timestamp_msecs );
  return context;
}

DatabaseSealContext& DatabaseSealContext::add( const QUuid& uuid )
{
  appendField( uuid.toRfc4122() );
  return *this;
}

DatabaseSealContext& DatabaseSealContext::add( qint64 number )
{
  char bytes[ sizeof( qint64 ) ];
  qToBigEndian( number, bytes );
  appendField( QByteArray( bytes, sizeof( bytes ) ) );
  return *this;
}

DatabaseSealContext& DatabaseSealContext::add( const QByteArray& bytes )
{
  appendField( bytes );
  return *this;
}

DatabaseSealContext& DatabaseSealContext::add( const QString& text )
{
  appendField( text.toUtf8() );
  return *this;
}

void DatabaseSealContext::appendField( const QByteArray& field )
{
  char length[ sizeof( quint32 ) ];
  qToBigEndian( static_cast<quint32>( field.size() ), length );
  m_bytes.append( length, sizeof( length ) );
  m_bytes.append( field );
}
