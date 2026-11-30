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

#include "MeshSeenFilter.h"

#include <QtEndian>

namespace
{
constexpr int c_words = MeshSeenFilter::c_bits / 64;

/** The two 32-bit halves of a key's first 8 bytes; a shorter key is padded with zeros. */
void halvesOf( const QByteArray& key, quint32* first, quint32* second )
{
  uchar bytes[ 8 ] = {};
  for( int i = 0; i < 8 && i < key.size(); ++i )
    bytes[ i ] = static_cast<uchar>( key.at( i ) );
  *first = qFromBigEndian<quint32>( bytes );
  *second = qFromBigEndian<quint32>( bytes + 4 ) | 1u; // odd: every position differs
}

[[nodiscard]] quint32 positionOf( quint32 first, quint32 second, int i ) noexcept
{
  return ( first + static_cast<quint32>( i ) * second ) % static_cast<quint32>( MeshSeenFilter::c_bits );
}
} // anonymous namespace

MeshSeenFilter::MeshSeenFilter( qint64 window_msecs )
  : m_windowMsecs( window_msecs ),
    m_current( c_words, 0 ),
    m_previous( c_words, 0 )
{
}

void MeshSeenFilter::setWindowMsecs( qint64 window_msecs ) noexcept
{
  m_windowMsecs = window_msecs;
}

void MeshSeenFilter::insert( const QByteArray& key, qint64 now_msecs )
{
  turnIfDue( now_msecs );
  if( m_currentSinceMsecs < 0 )
    m_currentSinceMsecs = now_msecs;
  if( m_currentCount >= c_capacity )
  {
    ++m_earlyTurns; // full before its window ended: turned rather than filled
    turn( now_msecs );
  }
  set( m_current, key );
  ++m_currentCount;
}

bool MeshSeenFilter::contains( const QByteArray& key, qint64 now_msecs )
{
  turnIfDue( now_msecs );
  return test( m_current, key ) || test( m_previous, key );
}

int MeshSeenFilter::currentCount() const noexcept
{
  return m_currentCount;
}

quint64 MeshSeenFilter::earlyTurns() const noexcept
{
  return m_earlyTurns;
}

void MeshSeenFilter::turnIfDue( qint64 now_msecs )
{
  if( m_currentSinceMsecs < 0 || now_msecs - m_currentSinceMsecs < m_windowMsecs )
    return;
  // Two windows or more without a key: the previous one is past its time too.
  if( now_msecs - m_currentSinceMsecs >= 2 * m_windowMsecs )
  {
    m_previous.fill( 0 );
    m_current.fill( 0 );
    m_currentCount = 0;
    m_currentSinceMsecs = -1;
    return;
  }
  turn( now_msecs );
}

void MeshSeenFilter::turn( qint64 now_msecs )
{
  m_previous.swap( m_current );
  m_current.fill( 0 );
  m_currentCount = 0;
  m_currentSinceMsecs = now_msecs;
}

bool MeshSeenFilter::test( const QList<quint64>& bits, const QByteArray& key )
{
  quint32 first = 0;
  quint32 second = 0;
  halvesOf( key, &first, &second );
  for( int i = 0; i < c_hashes; ++i )
  {
    const quint32 position = positionOf( first, second, i );
    if( ( bits.at( position / 64 ) & ( quint64( 1 ) << ( position % 64 ) ) ) == 0 )
      return false;
  }
  return true;
}

void MeshSeenFilter::set( QList<quint64>& bits, const QByteArray& key )
{
  quint32 first = 0;
  quint32 second = 0;
  halvesOf( key, &first, &second );
  for( int i = 0; i < c_hashes; ++i )
  {
    const quint32 position = positionOf( first, second, i );
    bits[ position / 64 ] |= quint64( 1 ) << ( position % 64 );
  }
}
