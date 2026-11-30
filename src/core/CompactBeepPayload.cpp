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


#include "CompactBeepPayload.h"
#include "CompactPairKeys.h"

#include <QDataStream>
#include <QIODevice>
#include <QRandomGenerator>

#include <openssl/crypto.h>

#include <algorithm>
#include <array>

namespace
{

/** Format revision: fields are only ever appended. */
constexpr quint8 c_formatVersion = 2;
constexpr quint8 c_oldestReadableVersion = 1;

/** A beep slot's label, with its NUL: what it MACs is never another packet's bytes. */
constexpr char c_slotLabel[] = "beebeep-compact-beep-slot-v1";

[[nodiscard]] QByteArray randomSlot()
{
  std::array<quint32, 2> words{};
  QRandomGenerator::system()->fillRange( words.data(), static_cast<qsizetype>( words.size() ) );
  return QByteArray( reinterpret_cast<const char*>( words.data() ), CompactBeepPayload::c_slotSize );
}

} // anonymous namespace

CompactBeepPayload::CompactBeepPayload( const QUuid& message_uuid, quint32 sent_at_secs, const QString& text, const QString& name )
 : m_messageUuid( message_uuid ),
   m_sentAtSecs( sent_at_secs ),
   m_text( text ),
   m_name( name )
{
}

QByteArray CompactBeepPayload::slotData( const QByteArray& session_public_key ) const
{
  QByteArray data( c_slotLabel, static_cast<qsizetype>( sizeof( c_slotLabel ) ) );
  data.append( session_public_key );
  data.append( m_messageUuid.toRfc4122() );
  return data;
}

bool CompactBeepPayload::addRecipient( const CompactPairKeys& keys, const QByteArray& session_public_key )
{
  if( !keys.isValid() || m_slots.size() >= c_slotCount )
    return false;
  m_slots.append( keys.macFromLocal( slotData( session_public_key ) ).left( c_slotSize ) );
  return true;
}

void CompactBeepPayload::fillUnusedSlots()
{
  while( m_slots.size() < c_slotCount )
    m_slots.append( randomSlot() );
}

bool CompactBeepPayload::fillUnusedSlotsWith( const QByteArray& filler )
{
  const qsizetype left = std::max<qsizetype>( 0, c_slotCount - m_slots.size() );
  if( filler.size() != left * c_slotSize )
    return false;
  for( qsizetype i = 0; i < left; ++i )
    m_slots.append( filler.mid( i * c_slotSize, c_slotSize ) );
  return true;
}

bool CompactBeepPayload::isFromPeer( const CompactPairKeys& keys, const QByteArray& session_public_key ) const
{
  if( !keys.isValid() )
    return false;
  const QByteArray expected = keys.macFromPeer( slotData( session_public_key ) ).left( c_slotSize );
  bool found = false;
  for( const QByteArray& slot : m_slots ) // every slot compared, found or not
    found = ( CRYPTO_memcmp( expected.constData(), slot.constData(), static_cast<std::size_t>( c_slotSize ) ) == 0 ) || found;
  return found;
}

QByteArray CompactBeepPayload::toByteArray() const
{
  const QByteArray utf8 = m_text.toUtf8();
  const QByteArray name = m_name.toUtf8();
  if( m_messageUuid.isNull() || utf8.size() > c_maxTextBytes || name.size() > c_maxNameBytes || m_slots.size() > c_slotCount )
    return QByteArray();

  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream << c_formatVersion;
  const QByteArray uuid = m_messageUuid.toRfc4122();
  stream.writeRawData( uuid.constData(), static_cast<int>( uuid.size() ) );
  stream << m_sentAtSecs << static_cast<quint16>( utf8.size() );
  stream.writeRawData( utf8.constData(), static_cast<int>( utf8.size() ) );
  stream << static_cast<quint8>( name.size() );
  stream.writeRawData( name.constData(), static_cast<int>( name.size() ) );
  stream << static_cast<quint8>( m_slots.size() );
  for( const QByteArray& slot : m_slots )
    stream.writeRawData( slot.constData(), static_cast<int>( slot.size() ) );
  return bytes;
}

CompactBeepPayload CompactBeepPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;
  QByteArray uuid( 16, Qt::Uninitialized );
  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion || stream.readRawData( uuid.data(), 16 ) != 16 )
    return CompactBeepPayload();
  CompactBeepPayload payload;
  payload.m_messageUuid = QUuid::fromRfc4122( uuid );
  quint16 length = 0;
  stream >> payload.m_sentAtSecs >> length;
  if( stream.status() != QDataStream::Ok )
    return CompactBeepPayload();

  QByteArray utf8( length, Qt::Uninitialized );
  if( stream.readRawData( utf8.data(), length ) != length )
    return CompactBeepPayload();
  payload.m_text = QString::fromUtf8( utf8 );

  if( version >= 2 )
  {
    quint8 name_length = 0;
    stream >> name_length;
    QByteArray name( name_length, Qt::Uninitialized );
    if( stream.status() != QDataStream::Ok || stream.readRawData( name.data(), name_length ) != name_length )
      return CompactBeepPayload();
    payload.m_name = QString::fromUtf8( name );
    quint8 slot_count = 0;
    stream >> slot_count;
    if( stream.status() != QDataStream::Ok )
      return CompactBeepPayload();
    for( int i = 0; i < slot_count; ++i )
    {
      QByteArray slot( c_slotSize, Qt::Uninitialized );
      if( stream.readRawData( slot.data(), static_cast<int>( c_slotSize ) ) != c_slotSize )
        return CompactBeepPayload();
      payload.m_slots.append( slot );
    }
  }

  if( ok != nullptr )
    *ok = true;
  return payload;
}
