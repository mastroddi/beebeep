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


#include "CompactPresencePayload.h"

#include <QDataStream>
#include <QIODevice>

namespace
{

/** Format revision: fields are only ever appended. */
constexpr quint8 c_formatVersion = 2;

/** The version that added the hop limit. */
constexpr quint8 c_hopLimitVersion = 2;
constexpr quint8 c_oldestReadableVersion = 1;


} // anonymous namespace

CompactPresencePayload::CompactPresencePayload( quint64 counter, quint16 validity_minutes, quint8 flags, const QByteArray& beacon_id,
                                                std::optional<quint8> hop_limit )
 : m_counter( counter ),
   m_validityMinutes( validity_minutes ),
   m_flags( flags ),
   m_beaconId( beacon_id.size() == c_beaconIdSize && beacon_id.count( '\0' ) < c_beaconIdSize ? beacon_id : QByteArray() ),
   m_hopLimit( hop_limit )
{
}

QByteArray CompactPresencePayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream << c_formatVersion << m_counter << m_validityMinutes << m_flags;
  const QByteArray beacon_id = m_beaconId.isEmpty() ? QByteArray( c_beaconIdSize, '\0' ) : m_beaconId;
  stream.writeRawData( beacon_id.constData(), static_cast<int>( c_beaconIdSize ) );
  stream << m_hopLimit.value_or( 0 );
  return bytes;
}

CompactPresencePayload CompactPresencePayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  quint64 counter = 0;
  quint16 validity_minutes = 0;
  quint8 flags = 0;
  stream >> version >> counter >> validity_minutes >> flags;
  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return CompactPresencePayload();

  QByteArray beacon_id;
  beacon_id.resize( c_beaconIdSize );
  if( stream.readRawData( beacon_id.data(), static_cast<int>( c_beaconIdSize ) ) != c_beaconIdSize )
    return CompactPresencePayload();

  std::optional<quint8> hop_limit;
  if( version >= c_hopLimitVersion )
  {
    quint8 written = 0;
    stream >> written;
    if( stream.status() != QDataStream::Ok )
      return CompactPresencePayload();
    hop_limit = written;
  }

  if( ok != nullptr )
    *ok = true;
  return CompactPresencePayload( counter, validity_minutes, flags, beacon_id, hop_limit );
}
