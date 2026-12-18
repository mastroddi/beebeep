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

#include "GroupMemberNames.h"
#include "GroupTrailingAspect.h"

#include <QDataStream>
#include <QIODevice>

#include <algorithm>

namespace
{

/** The value's format: bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_valueVersion = 1;

/** The version and the count, before the names. */
constexpr qsizetype c_headBytes = 1 + 4;

/** What an entry takes beside its name: the uuid and the name's length. Also the least an entry can be. */
constexpr qsizetype c_entryHeadBytes = 16 + 4;

void prepare( QDataStream& stream )
{
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
}

/** Reads the fields this build knows, and where they end; false for a value that does not read. */
bool readValue( const QByteArray& bytes, quint8& version, QMap<QUuid, QString>& names, qsizetype& known_bytes )
{
  QDataStream stream( bytes );
  prepare( stream );
  quint32 count = 0;
  stream >> version >> count;
  if( stream.status() != QDataStream::Ok || version < 1 || count > static_cast<quint64>( bytes.size() / c_entryHeadBytes ) )
    return false;
  for( quint32 i = 0; i < count; ++i )
  {
    QUuid uuid;
    QByteArray name;
    stream >> uuid >> name;
    if( stream.status() != QDataStream::Ok )
      return false;
    if( !uuid.isNull() && !names.contains( uuid ) )
      names.insert( uuid, QString::fromUtf8( name ) );
  }
  known_bytes = static_cast<qsizetype>( stream.device()->pos() );
  return true;
}

} // anonymous namespace

QByteArray GroupMemberNames::toByteArray( const QByteArray& received_value ) const
{
  quint8 version = c_valueVersion;
  QByteArray newer_part;
  quint8 received_version = 0;
  QMap<QUuid, QString> received_names;
  qsizetype known_bytes = 0;
  if( readValue( received_value, received_version, received_names, known_bytes ) )
  {
    version = std::max( version, received_version );
    newer_part = received_value.mid( known_bytes );
  }

  QByteArray entries;
  QDataStream entries_stream( &entries, QIODevice::WriteOnly );
  prepare( entries_stream );
  quint32 count = 0;
  for( auto it = m_names.cbegin(); it != m_names.cend(); ++it )
  {
    const QByteArray name = it.value().toUtf8();
    if( c_headBytes + entries.size() + c_entryHeadBytes + name.size() + newer_part.size() > GroupTrailingAspect::c_maxValueBytes )
      continue;
    entries_stream << it.key() << name;
    ++count;
  }

  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  prepare( stream );
  stream << version << count;
  bytes.append( entries );
  bytes.append( newer_part );
  return bytes;
}

GroupMemberNames GroupMemberNames::fromByteArray( const QByteArray& bytes, bool* ok )
{
  quint8 version = 0;
  QMap<QUuid, QString> names;
  qsizetype known_bytes = 0;
  const bool reads = readValue( bytes, version, names, known_bytes );
  if( ok )
    *ok = reads;
  return reads ? GroupMemberNames( names ) : GroupMemberNames();
}
