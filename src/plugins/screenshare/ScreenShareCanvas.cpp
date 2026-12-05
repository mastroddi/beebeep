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


#include "ScreenShareCanvas.h"
#include "ScreenShareImageCodec.h"

#include <QtEndian>

#include <algorithm>
#include <cstring>

namespace
{

/** The largest pointer image taken: anything bigger is not a pointer. */
constexpr int c_maxCursorEdge = 256;

void setError( QString* error, const QString& text )
{
  if( error != nullptr )
    *error = text;
}

} // namespace

ScreenShareCanvas::ScreenShareCanvas( qint64 cache_bytes )
  : m_cacheBudget( std::max<qint64>( 0, cache_bytes ) )
{
}

bool ScreenShareCanvas::apply( const ScreenShareFramePayload& part, QString* error )
{
  const QSize size( part.width(), part.height() );
  if( part.hasFlag( ScreenShareFramePayload::Keyframe ) && part.partIndex() == 0 )
  {
    if( size.isEmpty() )
    {
      setError( error, QStringLiteral( "a keyframe of no size" ) );
      return false;
    }
    if( !ScreenShareFramePayload::isPlausibleSize( size.width(), size.height() ) )
    {
      setError( error, QStringLiteral( "a %1 x %2 picture is larger than any screen" ).arg( size.width() ).arg( size.height() ) );
      return false;
    }
    m_cache.clear();
    m_cachedBytes = 0;
    m_image = QImage( size, QImage::Format_RGB32 );
    if( m_image.isNull() )
    {
      setError( error, QStringLiteral( "no memory for a %1 x %2 picture" ).arg( size.width() ).arg( size.height() ) );
      return false;
    }
    m_image.fill( 0xFF000000u );
  }
  else if( m_image.isNull() )
  {
    setError( error, QStringLiteral( "a part before any keyframe" ) );
    return false;
  }
  else if( size != m_image.size() )
  {
    setError( error, QStringLiteral( "the size changed without a keyframe" ) );
    return false;
  }
  m_cursor = QPoint( part.cursorX(), part.cursorY() );
  for( const ScreenShareOperation& operation : part.operations() )
  {
    if( !applyOperation( operation, error ) )
      return false;
    ++m_operationsApplied[ static_cast<int>( operation.kind ) ];
  }
  return true;
}

bool ScreenShareCanvas::applyOperation( const ScreenShareOperation& operation, QString* error )
{
  const QRect bounds = m_image.rect();
  switch( operation.kind )
  {
  case ScreenShareOperation::Kind::Fill:
    if( operation.rect.isEmpty() || !bounds.contains( operation.rect ) )
    {
      setError( error, QStringLiteral( "a fill outside the picture" ) );
      return false;
    }
    fill( operation.rect, operation.color );
    return true;
  case ScreenShareOperation::Kind::Image:
  {
    if( operation.rect.isEmpty() || !bounds.contains( operation.rect ) )
    {
      setError( error, QStringLiteral( "an image outside the picture" ) );
      return false;
    }
    const QImage tile = ScreenShareImageCodec::decode( operation.codec, operation.bytes, operation.rect.size() );
    if( tile.isNull() )
    {
      setError( error, QStringLiteral( "an image that does not decode to its %1 x %2" ).arg( operation.rect.width() ).arg( operation.rect.height() ) );
      return false;
    }
    draw( tile, operation.rect.topLeft() );
    if( operation.slot >= 0 )
      store( operation.slot, tile );
    return true;
  }
  case ScreenShareOperation::Kind::CacheRef:
  {
    const auto it = m_cache.constFind( operation.slot );
    if( it == m_cache.constEnd() || it->image.size() != operation.rect.size() || !bounds.contains( operation.rect ) )
    {
      setError( error, QStringLiteral( "a cache slot that is not there" ) );
      return false;
    }
    draw( it->image, operation.rect.topLeft() );
    ++m_cacheHits;
    return true;
  }
  case ScreenShareOperation::Kind::Copy:
  {
    const QRect destination( operation.destination, operation.rect.size() );
    if( operation.rect.isEmpty() || !bounds.contains( operation.rect ) || !bounds.contains( destination ) )
    {
      setError( error, QStringLiteral( "a copy outside the picture" ) );
      return false;
    }
    copy( operation.rect, operation.destination );
    return true;
  }
  case ScreenShareOperation::Kind::CursorShape:
  {
    const int width = operation.rect.width();
    const int height = operation.rect.height();
    if( width <= 0 || height <= 0 || width > c_maxCursorEdge || height > c_maxCursorEdge
        || operation.bytes.size() != static_cast<qsizetype>( width ) * height * 4 )
    {
      setError( error, QStringLiteral( "a pointer shape that is not one" ) );
      return false;
    }
    QImage shape( width, height, QImage::Format_ARGB32 );
    const auto* source = reinterpret_cast<const uchar*>( operation.bytes.constData() );
    for( int y = 0; y < height; ++y )
    {
      auto* line = reinterpret_cast<quint32*>( shape.scanLine( y ) );
      for( int x = 0; x < width; ++x, source += 4 )
        line[ x ] = qFromBigEndian<quint32>( source );
    }
    m_cursorShape = shape;
    m_cursorHotSpot = operation.hotSpot;
    return true;
  }
  case ScreenShareOperation::Kind::NumKinds:
    break;
  }
  setError( error, QStringLiteral( "an operation of no known kind" ) );
  return false;
}

void ScreenShareCanvas::fill( const QRect& rect, quint32 color )
{
  const quint32 opaque = color | 0xFF000000u;
  for( int y = rect.top(); y <= rect.bottom(); ++y )
  {
    auto* line = reinterpret_cast<quint32*>( m_image.scanLine( y ) );
    std::fill( line + rect.left(), line + rect.left() + rect.width(), opaque );
  }
}

void ScreenShareCanvas::draw( const QImage& tile, const QPoint& at )
{
  const size_t row_bytes = static_cast<size_t>( tile.width() ) * 4;
  for( int y = 0; y < tile.height(); ++y )
    std::memcpy( m_image.scanLine( at.y() + y ) + static_cast<size_t>( at.x() ) * 4, tile.constScanLine( y ), row_bytes );
}

void ScreenShareCanvas::copy( const QRect& source, const QPoint& destination )
{
  // Rows in the order that never reads a row already overwritten; memmove within a row for a sideways overlap.
  const size_t row_bytes = static_cast<size_t>( source.width() ) * 4;
  const int rows = source.height();
  const bool bottom_up = destination.y() > source.y();
  for( int step = 0; step < rows; ++step )
  {
    const int row = bottom_up ? rows - 1 - step : step;
    const uchar* from = m_image.constScanLine( source.y() + row ) + static_cast<size_t>( source.x() ) * 4;
    uchar* to = m_image.scanLine( destination.y() + row ) + static_cast<size_t>( destination.x() ) * 4;
    std::memmove( to, from, row_bytes );
  }
}

void ScreenShareCanvas::store( qint32 slot, const QImage& tile )
{
  const auto existing = m_cache.constFind( slot );
  if( existing != m_cache.constEnd() )
    m_cachedBytes -= existing->image.sizeInBytes();
  m_cache.insert( slot, ScreenShareCachedTile{ tile, ++m_storedCount } );
  m_cachedBytes += tile.sizeInBytes();
  while( m_cachedBytes > m_cacheBudget && !m_cache.isEmpty() )
  {
    // Never by the sharer's own count: it fills the cache within the viewer's budget. Safe all the same.
    auto oldest = std::min_element( m_cache.begin(), m_cache.end(),
                                    []( const ScreenShareCachedTile& a, const ScreenShareCachedTile& b ) { return a.storedOrder < b.storedOrder; } );
    m_cachedBytes -= oldest->image.sizeInBytes();
    m_cache.erase( oldest );
  }
}
