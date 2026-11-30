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


#include "ScreenShareDamage.h"

#include <QHashFunctions>

#include <algorithm>
#include <cstring>

namespace
{

/** The changes a tile remembers: enough for the highest lossyFramesPerSecond the configuration admits. */
constexpr int c_maxRememberedChanges = 30;
/** The window the heat counts in. */
constexpr qint64 c_heatWindowMsecs = 1000;

} // namespace

ScreenShareDamage::ScreenShareDamage( int tile_size, quint64 seed )
  : m_tileSize( std::max( 16, tile_size ) )
  , m_seed( seed )
{
}

QRect ScreenShareDamage::tileRect( int index ) const
{
  const int column = index % std::max( 1, m_columns );
  const int row = index / std::max( 1, m_columns );
  const QRect tile( column * m_tileSize, row * m_tileSize, m_tileSize, m_tileSize );
  return tile.intersected( m_frame.rect() );
}

quint64 ScreenShareDamage::hashOf( const QRect& rect ) const
{
  size_t hash = qHashMulti( static_cast<size_t>( m_seed ), rect.width(), rect.height() );
  const qsizetype row_bytes = static_cast<qsizetype>( rect.width() ) * 4;
  for( int y = rect.top(); y <= rect.bottom(); ++y )
    hash = qHashBits( m_frame.constScanLine( y ) + static_cast<qsizetype>( rect.left() ) * 4, static_cast<size_t>( row_bytes ), hash );
  return hash != 0 ? static_cast<quint64>( hash ) : 1; // 0 is a viewer's "holds nothing known"
}

bool ScreenShareDamage::sameAsPrevious( const QImage& frame, const QRect& rect ) const
{
  const size_t row_bytes = static_cast<size_t>( rect.width() ) * 4;
  for( int y = rect.top(); y <= rect.bottom(); ++y )
  {
    if( std::memcmp( frame.constScanLine( y ) + static_cast<size_t>( rect.left() ) * 4, m_frame.constScanLine( y ) + static_cast<size_t>( rect.left() ) * 4, row_bytes ) != 0 )
      return false;
  }
  return true;
}

void ScreenShareDamage::update( const QImage& frame, qint64 now_msecs )
{
  const QImage rgb = frame.format() == QImage::Format_RGB32 ? frame : frame.convertToFormat( QImage::Format_RGB32 );
  const bool whole = m_frame.isNull() || rgb.size() != m_frame.size();
  ++m_generation;
  m_changedArea = QRect();
  if( whole )
  {
    m_previous = QImage(); // nothing of another size is held in step with it
    m_frame = rgb;
    m_columns = ( rgb.width() + m_tileSize - 1 ) / m_tileSize;
    m_rows = ( rgb.height() + m_tileSize - 1 ) / m_tileSize;
    m_hashes.assign( static_cast<qsizetype>( m_columns ) * m_rows, 0 );
    m_changes.assign( m_hashes.size(), {} );
    for( int index = 0; index < tileCount(); ++index )
      m_hashes[ index ] = hashOf( tileRect( index ) );
    m_previousHashes = m_hashes;
    m_lastChangedTiles = tileCount();
    return;
  }

  QList<int> changed;
  for( int index = 0; index < tileCount(); ++index )
  {
    if( !sameAsPrevious( rgb, tileRect( index ) ) )
      changed.append( index );
  }
  m_previous = m_frame; // implicitly shared: no copy of the pixels
  m_previousHashes = m_hashes;
  m_frame = rgb;
  for( const int index : std::as_const( changed ) )
  {
    m_changedArea = m_changedArea.united( tileRect( index ) );
    m_hashes[ index ] = hashOf( tileRect( index ) );
    QList<qint64>& times = m_changes[ index ];
    times.append( now_msecs );
    if( times.size() > c_maxRememberedChanges )
      times.removeFirst();
  }
  m_lastChangedTiles = static_cast<int>( changed.size() );
}

bool ScreenShareDamage::isMoving( int index, qint64 now_msecs, int changes_per_second ) const
{
  const QList<qint64>& times = m_changes.at( index );
  const int needed = std::clamp( changes_per_second, 1, c_maxRememberedChanges );
  if( times.size() < needed )
    return false;
  return now_msecs - times.at( times.size() - needed ) <= c_heatWindowMsecs;
}
