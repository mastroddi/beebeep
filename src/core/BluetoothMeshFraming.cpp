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


#include "BluetoothMeshFraming.h"

#include <utility>

namespace
{

/** Set on every chunk but the last of a frame. */
constexpr quint8 c_moreFollows = 0x80;

/** Set on every chunk but the first of a frame. */
constexpr quint8 c_continuation = 0x40;

/** What the two marks leave of a first chunk's byte: the hop byte. */
constexpr quint8 c_hopMask = 0x3F;

} // anonymous namespace

QList<QByteArray> BluetoothMeshFraming::chunks( const QByteArray& frame, int chunk_size )
{
  if( frame.size() < 2 || frame.size() > c_maxFrameSize || chunk_size < 2 || ( static_cast<quint8>( frame.at( 0 ) ) & ~c_hopMask ) != 0 )
    return {};
  if( frame.size() <= chunk_size )
    return { frame };

  QList<QByteArray> writes;
  QByteArray first = frame.left( chunk_size );
  first[ 0 ] = static_cast<char>( static_cast<quint8>( first.at( 0 ) ) | c_moreFollows );
  writes.append( first );

  const qsizetype piece = chunk_size - 1;
  for( qsizetype offset = chunk_size; offset < frame.size(); offset += piece )
  {
    const bool last = offset + piece >= frame.size();
    QByteArray next( 1, static_cast<char>( c_continuation | ( last ? 0 : c_moreFollows ) ) );
    next.append( frame.mid( offset, piece ) );
    writes.append( next );
  }
  return writes;
}

QByteArray BluetoothMeshFraming::feed( const QByteArray& chunk )
{
  if( chunk.isEmpty() )
    return QByteArray();

  const quint8 mark = static_cast<quint8>( chunk.at( 0 ) );
  const bool more = ( mark & c_moreFollows ) != 0;
  if( ( mark & c_continuation ) != 0 )
  {
    if( m_pending.isEmpty() )
      return QByteArray(); // a stray continuation: its first chunk was lost
    m_pending.append( chunk.mid( 1 ) );
  }
  else
  {
    m_pending = chunk; // a new frame: whatever was unfinished is dropped
    m_pending[ 0 ] = static_cast<char>( mark & c_hopMask );
  }

  if( m_pending.size() > c_maxFrameSize )
  {
    m_pending.clear();
    return QByteArray();
  }
  if( more )
    return QByteArray();
  return std::exchange( m_pending, QByteArray() );
}
