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

#include "WireList.h"

#include <QDataStream>
#include <QIODevice>

#include <algorithm>

namespace
{
/** A QUuid on the wire: 16 bytes. */
constexpr qsizetype c_uuidBytes = 16;

/** A QByteArray on the wire at its smallest: its quint32 length alone. */
constexpr qsizetype c_minByteArrayBytes = 4;

/** A QString on the wire at its smallest: its quint32 length alone. */
constexpr qsizetype c_minStringBytes = 4;
}

namespace WireList
{

quint32 readCount( QDataStream& stream, quint32 max_count, qsizetype min_element_bytes )
{
  quint32 count = 0;
  stream >> count;
  if( stream.status() != QDataStream::Ok )
    return 0;

  const qsizetype bytes_left = stream.device() != nullptr ? stream.device()->bytesAvailable() : 0;
  const qsizetype element_bytes = std::max<qsizetype>( min_element_bytes, 1 );
  if( count > max_count || static_cast<qsizetype>( count ) > bytes_left / element_bytes )
  {
    stream.setStatus( QDataStream::ReadCorruptData );
    return 0;
  }
  return count;
}

QList<QUuid> readUuids( QDataStream& stream, quint32 max_count )
{
  const quint32 count = readCount( stream, max_count, c_uuidBytes );
  QList<QUuid> uuids;
  if( stream.status() != QDataStream::Ok )
    return uuids;
  uuids.reserve( count );
  for( quint32 i = 0; i < count && stream.status() == QDataStream::Ok; ++i )
  {
    QUuid uuid;
    stream >> uuid;
    uuids.append( uuid );
  }
  if( stream.status() != QDataStream::Ok )
    uuids.clear();
  return uuids;
}

QList<QByteArray> readByteArrays( QDataStream& stream, quint32 max_count )
{
  const quint32 count = readCount( stream, max_count, c_minByteArrayBytes );
  QList<QByteArray> arrays;
  if( stream.status() != QDataStream::Ok )
    return arrays;
  arrays.reserve( count );
  for( quint32 i = 0; i < count && stream.status() == QDataStream::Ok; ++i )
  {
    QByteArray array;
    stream >> array; // Qt's reader grows in steps: an array's length is never one allocation
    arrays.append( array );
  }
  if( stream.status() != QDataStream::Ok )
    arrays.clear();
  return arrays;
}

QStringList readStrings( QDataStream& stream, quint32 max_count )
{
  const quint32 count = readCount( stream, max_count, c_minStringBytes );
  QStringList strings;
  if( stream.status() != QDataStream::Ok )
    return strings;
  strings.reserve( count );
  for( quint32 i = 0; i < count && stream.status() == QDataStream::Ok; ++i )
  {
    QString string;
    stream >> string; // Qt's reader grows in steps: a string's length is never one allocation
    strings.append( string );
  }
  if( stream.status() != QDataStream::Ok )
    strings.clear();
  return strings;
}

} // namespace WireList
