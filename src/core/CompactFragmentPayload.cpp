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


#include "CompactFragmentPayload.h"
#include "CompactEnvelopeKind.h"

#include <QRandomGenerator>

#include <algorithm>

namespace
{

/** Format revision: the piece runs to the end, nothing is appended after it. */
constexpr quint8 c_formatVersion = 1;
constexpr quint8 c_oldestReadableVersion = 1;

} // anonymous namespace

CompactFragmentPayload::CompactFragmentPayload( quint16 group, int index, int count, const QByteArray& bytes )
 : m_group( group ),
   m_index( index ),
   m_count( count ),
   m_bytes( bytes )
{
}

bool CompactFragmentPayload::isWellFormed() const noexcept
{
  return m_index >= 0 && m_index < m_count && m_count <= c_maxPieces && !m_bytes.isEmpty();
}

QByteArray CompactFragmentPayload::toByteArray() const
{
  if( !isWellFormed() )
    return QByteArray();

  QByteArray packet;
  packet.reserve( c_overhead + m_bytes.size() );
  packet.append( static_cast<char>( c_formatVersion ) );
  packet.append( static_cast<char>( CompactEnvelopeKind::Fragment ) );
  packet.append( static_cast<char>( m_group >> 8 ) );
  packet.append( static_cast<char>( m_group & 0xFF ) );
  packet.append( static_cast<char>( ( m_index << 4 ) | ( m_count - 1 ) ) );
  packet.append( m_bytes );
  return packet;
}

CompactFragmentPayload CompactFragmentPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  if( bytes.size() < c_overhead )
    return CompactFragmentPayload();
  const quint8 version = static_cast<quint8>( bytes.at( 0 ) );
  if( version < c_oldestReadableVersion || static_cast<quint8>( bytes.at( 1 ) ) != static_cast<quint8>( CompactEnvelopeKind::Fragment ) )
    return CompactFragmentPayload();

  const quint16 group = static_cast<quint16>( ( static_cast<quint8>( bytes.at( 2 ) ) << 8 ) | static_cast<quint8>( bytes.at( 3 ) ) );
  const quint8 position = static_cast<quint8>( bytes.at( 4 ) );
  const CompactFragmentPayload payload( group, position >> 4, ( position & 0x0F ) + 1, bytes.mid( c_overhead ) );

  if( ok != nullptr )
    *ok = true;
  return payload;
}

QList<QByteArray> CompactFragmentPayload::cut( const QByteArray& envelope, qsizetype packet_size, int max_pieces, bool* ok )
{
  return cutWithGroup( envelope, packet_size, max_pieces, static_cast<quint16>( QRandomGenerator::system()->generate() ), ok );
}

QList<QByteArray> CompactFragmentPayload::cutWithGroup( const QByteArray& envelope, qsizetype packet_size, int max_pieces, quint16 group, bool* ok )
{
  if( ok != nullptr )
    *ok = false;
  if( envelope.isEmpty() )
    return {};

  if( envelope.size() <= packet_size )
  {
    if( ok != nullptr )
      *ok = true;
    return { envelope };
  }

  const qsizetype piece_size = packet_size - c_overhead;
  if( piece_size < 1 )
    return {};
  const qsizetype count = ( envelope.size() + piece_size - 1 ) / piece_size;
  if( count > std::min( max_pieces, c_maxPieces ) )
    return {};

  QList<QByteArray> packets;
  packets.reserve( count );
  for( qsizetype index = 0; index < count; ++index )
    packets.append( CompactFragmentPayload( group, static_cast<int>( index ), static_cast<int>( count ), envelope.mid( index * piece_size, piece_size ) ).toByteArray() );

  if( ok != nullptr )
    *ok = true;
  return packets;
}
