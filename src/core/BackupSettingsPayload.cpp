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

#include "BackupSettingsPayload.h"
#include "WireList.h"

#include <QDataStream>
#include <QIODevice>

#include <limits>

namespace
{

constexpr quint8 c_formatVersion = 1;

/** Sets stream to the payload's pinned form. */
void pin( QDataStream& stream )
{
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
}

/** Encodes value in its ValueType's form; false when it has none. */
bool encode( const QVariant& value, BackupSettingsPayload::ValueType* type, QByteArray* bytes )
{
  QDataStream stream( bytes, QIODevice::WriteOnly );
  pin( stream );
  switch( value.typeId() )
  {
  case QMetaType::QString:
    *type = BackupSettingsPayload::ValueType::String;
    stream << value.toString();
    return true;
  case QMetaType::QStringList:
    if( quint32( value.toStringList().size() ) > BackupSettingsPayload::c_maxListStrings )
      return false;
    *type = BackupSettingsPayload::ValueType::StringList;
    stream << value.toStringList();
    return true;
  case QMetaType::QByteArray:
    *type = BackupSettingsPayload::ValueType::ByteArray;
    stream << value.toByteArray();
    return true;
  case QMetaType::Bool:
    *type = BackupSettingsPayload::ValueType::Bool;
    stream << quint8( value.toBool() ? 1 : 0 );
    return true;
  case QMetaType::Int:
  case QMetaType::UInt:
  case QMetaType::LongLong:
    *type = BackupSettingsPayload::ValueType::Integer;
    stream << value.toLongLong();
    return true;
  case QMetaType::ULongLong:
    if( value.toULongLong() > quint64( std::numeric_limits<qint64>::max() ) )
      return false;
    *type = BackupSettingsPayload::ValueType::Integer;
    stream << value.toLongLong();
    return true;
  case QMetaType::Double:
  case QMetaType::Float:
    *type = BackupSettingsPayload::ValueType::Double;
    stream << value.toDouble();
    return true;
  default:
    return false;
  }
}

/** Decodes bytes of a known type; false when they do not hold it whole. */
bool decode( BackupSettingsPayload::ValueType type, const QByteArray& bytes, QVariant* value )
{
  QDataStream stream( bytes );
  pin( stream );
  switch( type )
  {
  case BackupSettingsPayload::ValueType::String:
  {
    QString text;
    stream >> text;
    *value = text;
    break;
  }
  case BackupSettingsPayload::ValueType::StringList:
  {
    // Never Qt's own reader: it reserves whatever count the bytes claim before it reads a string.
    *value = WireList::readStrings( stream, BackupSettingsPayload::c_maxListStrings );
    break;
  }
  case BackupSettingsPayload::ValueType::ByteArray:
  {
    QByteArray array;
    stream >> array;
    *value = array;
    break;
  }
  case BackupSettingsPayload::ValueType::Bool:
  {
    quint8 flag = 0;
    stream >> flag;
    if( flag > 1 )
      return false;
    *value = flag == 1;
    break;
  }
  case BackupSettingsPayload::ValueType::Integer:
  {
    qint64 number = 0;
    stream >> number;
    *value = number;
    break;
  }
  case BackupSettingsPayload::ValueType::Double:
  {
    double number = 0;
    stream >> number;
    *value = number;
    break;
  }
  case BackupSettingsPayload::ValueType::NumValueTypes:
    return false;
  }
  return stream.status() == QDataStream::Ok && stream.atEnd();
}

} // anonymous namespace

BackupSettingsPayload::BackupSettingsPayload( const QVariantMap& values )
{
  for( auto it = values.cbegin(); it != values.cend(); ++it )
  {
    ValueType type = ValueType::NumValueTypes;
    QByteArray bytes;
    if( encode( it.value(), &type, &bytes ) )
      m_values.insert( it.key(), it.value() );
    else
      ++m_droppedCount;
  }
}

QByteArray BackupSettingsPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  pin( stream );
  stream << c_formatVersion << quint32( m_values.size() );
  for( auto it = m_values.cbegin(); it != m_values.cend(); ++it )
  {
    ValueType type = ValueType::NumValueTypes;
    QByteArray value_bytes;
    if( !encode( it.value(), &type, &value_bytes ) )
      continue; // never: the constructor and the reader keep only what encodes
    stream << it.key() << quint8( type ) << value_bytes;
  }
  return bytes;
}

BackupSettingsPayload BackupSettingsPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  pin( stream );
  quint8 version = 0;
  stream >> version;
  BackupSettingsPayload payload;
  if( version >= 1 )
  {
    quint32 count = 0;
    stream >> count;
    if( stream.status() != QDataStream::Ok || count > c_maxValues )
      return BackupSettingsPayload();
    for( quint32 i = 0; i < count; ++i )
    {
      QString key;
      quint8 type = 0;
      QByteArray value_bytes;
      stream >> key >> type >> value_bytes;
      if( stream.status() != QDataStream::Ok || key.isEmpty() || payload.m_values.contains( key ) )
        return BackupSettingsPayload();
      if( type == 0 || type >= quint8( ValueType::NumValueTypes ) )
      {
        ++payload.m_droppedCount; // a later build's form
        continue;
      }
      QVariant value;
      if( !decode( ValueType( type ), value_bytes, &value ) )
        return BackupSettingsPayload();
      payload.m_values.insert( key, value );
    }
  }
  if( stream.status() != QDataStream::Ok )
    return BackupSettingsPayload();

  if( ok != nullptr )
    *ok = true;
  return payload;
}
