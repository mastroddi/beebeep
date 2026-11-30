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


#include "BluetoothBeaconId.h"
#include "BluetoothDefaults.h"

#include <QRandomGenerator>

#include <array>

namespace BluetoothBeaconId
{

namespace
{

/** The byte holding an RFC 9562 UUID's version in its high nibble, and version 8's value there. */
constexpr qsizetype c_versionByte = 6;
constexpr quint8 c_version = 0x80;
/** The byte holding the variant in its two high bits, and the RFC variant's value there. */
constexpr qsizetype c_variantByte = 8;
constexpr quint8 c_variant = 0x80;

} // anonymous namespace

QByteArray fresh()
{
  std::array<quint32, c_size / sizeof( quint32 )> words{};
  QRandomGenerator::system()->fillRange( words.data(), static_cast<qsizetype>( words.size() ) );
  QByteArray beacon_id( reinterpret_cast<const char*>( words.data() ), c_size );
  beacon_id[ 0 ] = static_cast<char>( c_tag[ 0 ] );
  beacon_id[ 1 ] = static_cast<char>( c_tag[ 1 ] );
  beacon_id[ c_versionByte ] = static_cast<char>( ( static_cast<quint8>( beacon_id.at( c_versionByte ) ) & 0x0f ) | c_version );
  beacon_id[ c_variantByte ] = static_cast<char>( ( static_cast<quint8>( beacon_id.at( c_variantByte ) ) & 0x3f ) | c_variant );
  return beacon_id;
}

bool isMarked( const QByteArray& bytes ) noexcept
{
  return bytes.size() == c_size && static_cast<quint8>( bytes.at( 0 ) ) == c_tag[ 0 ] && static_cast<quint8>( bytes.at( 1 ) ) == c_tag[ 1 ] &&
         ( static_cast<quint8>( bytes.at( c_versionByte ) ) & 0xf0 ) == c_version && ( static_cast<quint8>( bytes.at( c_variantByte ) ) & 0xc0 ) == c_variant;
}

QBluetoothUuid toServiceUuid( const QByteArray& beacon_id )
{
  if( beacon_id.size() != c_size )
    return QBluetoothUuid();
  return QBluetoothUuid( QUuid::fromRfc4122( beacon_id ) );
}

QByteArray fromServiceUuids( const QList<QBluetoothUuid>& service_uuids )
{
  QByteArray found;
  for( const QBluetoothUuid& uuid : service_uuids )
  {
    if( uuid.isNull() || uuid == BluetoothDefaults::c_serviceUuid || uuid.minimumSize() != c_size )
      continue;
    const QByteArray bytes = uuid.toRfc4122();
    if( !isMarked( bytes ) || bytes == found )
      continue;
    if( !found.isEmpty() )
      return QByteArray(); // two beacon ids: which is today's cannot be told
    found = bytes;
  }
  return found;
}

} // namespace BluetoothBeaconId
