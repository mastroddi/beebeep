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


#include "ScreenShareEncoder.h"
#include "ScreenShareImageCodec.h"
#include "ScreenShareScrollDetector.h"
#include "ScreenShareTileClassifier.h"

#include <QRandomGenerator>
#include <QSemaphore>
#include <QSet>
#include <QThread>
#include <QtEndian>

#include <algorithm>
#include <atomic>
#include <cstring>

namespace
{

/** What one memo entry costs beyond its bytes: its key, its place in the order. */
constexpr qint64 c_memoEntryOverhead = 32;
/** Below this many tiles a thread, a frame is encoded on the encoder's own thread: starting helpers costs more. */
constexpr int c_tilesPerThreadMin = 4;

/** A solid rectangle of tiles being grown down the grid: its columns, its colour, its first and last row. */
struct SolidRect
{
  int firstColumn;
  int lastColumn;
  quint32 color;
  int topRow;
  int bottomRow;
};

} // namespace

ScreenShareEncoder::ScreenShareEncoder( const ScreenShareConfig& config, quint64 seed )
  : m_config( config )
  , m_damage( config.tileSize, seed )
  , m_threads( config.encodeThreads > 0 ? config.encodeThreads : std::max( 1, QThread::idealThreadCount() ) )
  , m_video( config.videoTilesMin, static_cast<qint64>( config.videoDetectSecs ) * 1000 )
{
  m_pool.setObjectName( QStringLiteral( "ScreenShareEncodePool" ) );
  m_pool.setMaxThreadCount( std::max( 1, m_threads - 1 ) ); // the encoder's own thread is the last one
}

void ScreenShareEncoder::setFrame( const QImage& frame, qint64 now_msecs )
{
  if( frame.isNull() )
    return;
  m_damage.update( frame, now_msecs );
  // The film's signal: the tiles moving at every capture -- but not those of a page scrolled, which the Copy brings.
  int moving = 0;
  for( int index = 0; index < m_damage.tileCount(); ++index )
    moving += m_damage.isMoving( index, now_msecs, m_config.lossyFramesPerSecond ) ? 1 : 0;
  if( moving >= m_config.videoTilesMin && m_config.scrollDetection && hasScroll() )
  {
    for( int index = 0; index < m_damage.tileCount(); ++index )
    {
      if( m_damage.tileRect( index ).intersects( m_scrollBand ) && m_damage.isMoving( index, now_msecs, m_config.lossyFramesPerSecond ) )
        --moving;
    }
  }
  m_videoTiles = moving;
  m_video.update( moving, now_msecs );
}

void ScreenShareEncoder::setCursor( const QPoint& position, const QImage& shape, const QPoint& hot_spot, quint64 serial )
{
  m_cursor = position;
  if( serial != m_cursorSerial )
  {
    m_cursorShape = shape.convertToFormat( QImage::Format_ARGB32 );
    m_cursorHotSpot = hot_spot;
    m_cursorSerial = serial;
  }
}

void ScreenShareEncoder::addViewer( const QUuid& viewer, quint32 codecs, quint32 cache_bytes )
{
  ScreenShareViewerTiles tiles;
  tiles.codecs = codecs & ScreenShareImageCodec::encodableCodecs(); // a codec this build cannot write is never sent
  const qint64 tile_bytes = static_cast<qint64>( m_config.tileSize ) * m_config.tileSize * 4;
  tiles.slotCount = m_config.cacheEnabled ? static_cast<int>( std::min<qint64>( cache_bytes / tile_bytes, 1 << 20 ) ) : 0;
  m_viewers.insert( viewer, tiles );
}

void ScreenShareEncoder::removeViewer( const QUuid& viewer )
{
  m_viewers.remove( viewer );
}

void ScreenShareEncoder::resetViewer( ScreenShareViewerTiles& tiles ) const
{
  const qsizetype count = m_damage.tileCount();
  tiles.held.assign( count, 0 );
  tiles.lossy.assign( count, false );
  tiles.heldSinceMsecs.assign( count, 0 );
  tiles.cursorShapeSerial = 0;
  tiles.slotOfHash.clear();
  tiles.hashOfSlot.clear();
  tiles.slotLossy.clear();
  tiles.slotsByUse.clear();
}

ScreenShareEncodedFrame ScreenShareEncoder::encodeFor( const QUuid& viewer, bool keyframe, qint64 now_msecs )
{
  ScreenShareEncodedFrame frame;
  frame.viewer = viewer;
  auto it = m_viewers.find( viewer );
  if( it == m_viewers.end() || m_damage.frame().isNull() )
    return frame;
  ScreenShareViewerTiles& tiles = it.value();
  const int count = m_damage.tileCount();
  if( tiles.held.size() != count )
    keyframe = true; // a first frame, or the screen changed size: everything again
  if( keyframe )
  {
    resetViewer( tiles );
    ++m_keyframes;
  }
  frame.keyframe = keyframe;
  frame.size = size();
  frame.cursor = m_cursor;

  // The pointer's shape, once per change.
  if( m_cursorSerial != 0 && tiles.cursorShapeSerial != m_cursorSerial && !m_cursorShape.isNull() )
  {
    QByteArray pixels( static_cast<qsizetype>( m_cursorShape.width() ) * m_cursorShape.height() * 4, Qt::Uninitialized );
    auto* to = reinterpret_cast<uchar*>( pixels.data() );
    for( int y = 0; y < m_cursorShape.height(); ++y )
    {
      const auto* line = reinterpret_cast<const quint32*>( m_cursorShape.constScanLine( y ) );
      for( int x = 0; x < m_cursorShape.width(); ++x, to += 4 )
        qToBigEndian<quint32>( line[ x ], to );
    }
    frame.operations.append( ScreenShareOperation::cursorShape( m_cursorShape.width(), m_cursorShape.height(), m_cursorHotSpot, pixels ) );
    tiles.cursorShapeSerial = m_cursorSerial;
  }

  // A scroll first, to a viewer whose picture is the previous capture: the Copy, then only what it does not bring.
  if( !keyframe && m_config.scrollDetection && isInStep( tiles ) && hasScroll() )
    applyScroll( tiles, frame, now_msecs );

  // What differs from what it holds; with nothing fresh, a refresh of what it holds lossy.
  QList<int> due;
  for( int index = 0; index < count; ++index )
  {
    if( tiles.held.at( index ) != m_damage.tileHash( index ) )
      due.append( index );
  }
  bool refresh = false;
  if( due.isEmpty() )
  {
    for( int index = 0; index < count; ++index )
    {
      if( tiles.lossy.at( index ) && now_msecs - tiles.heldSinceMsecs.at( index ) >= m_config.refreshDelayMsecs )
        due.append( index );
    }
    std::shuffle( due.begin(), due.end(), *QRandomGenerator::global() );
    if( due.size() > m_config.refreshTilesPerFrame )
      due.resize( m_config.refreshTilesPerFrame );
    refresh = !due.isEmpty();
    frame.tilesRefreshed = static_cast<int>( due.size() );
    m_tilesRefreshed += static_cast<quint64>( due.size() );
  }

  // Solid tiles first, merged into rectangles of one colour: runs along each grid row, then runs of the same span
  // and colour down the rows.
  QHash<int, quint32> solid;
  QList<int> images;
  for( const int index : std::as_const( due ) )
  {
    quint32 color = 0;
    if( isSolid( index, &color ) )
      solid.insert( index, color );
    else
      images.append( index );
  }
  QList<SolidRect> open;
  QList<SolidRect> closed;
  const int columns = m_damage.columns();
  for( int row = 0; row < m_damage.rows(); ++row )
  {
    QList<SolidRect> runs;
    for( int column = 0; column < columns; ++column )
    {
      const auto found = solid.constFind( row * columns + column );
      if( found == solid.constEnd() )
        continue;
      if( !runs.isEmpty() && runs.last().lastColumn == column - 1 && runs.last().color == found.value() )
        runs.last().lastColumn = column;
      else
        runs.append( SolidRect{ column, column, found.value(), row, row } );
    }
    QList<SolidRect> still_open;
    for( const SolidRect& run : std::as_const( runs ) )
    {
      auto above = std::find_if( open.begin(), open.end(), [ &run, row ]( const SolidRect& rect ) {
        return rect.firstColumn == run.firstColumn && rect.lastColumn == run.lastColumn && rect.color == run.color && rect.bottomRow == row - 1;
      } );
      if( above != open.end() )
      {
        SolidRect grown = *above;
        grown.bottomRow = row;
        open.erase( above );
        still_open.append( grown );
      }
      else
      {
        still_open.append( run );
      }
    }
    closed.append( open ); // what this row did not continue
    open = still_open;
  }
  closed.append( open );
  for( const SolidRect& rect : std::as_const( closed ) )
  {
    const QRect area = m_damage.tileRect( rect.topRow * columns + rect.firstColumn ).united( m_damage.tileRect( rect.bottomRow * columns + rect.lastColumn ) );
    frame.operations.append( ScreenShareOperation::fill( area, rect.color ) );
    ++m_fills;
  }
  for( auto solid_it = solid.constBegin(); solid_it != solid.constEnd(); ++solid_it )
  {
    tiles.held[ solid_it.key() ] = m_damage.tileHash( solid_it.key() );
    tiles.lossy[ solid_it.key() ] = false;
    tiles.heldSinceMsecs[ solid_it.key() ] = now_msecs;
    ++m_tilesFill;
  }

  // Then the images: a cache reference for what it holds in a slot, else classified and encoded -- the tiles of one
  // frame on several threads (the classifier only reads), what they encoded remembered after, in order.
  const bool caching = tiles.slotCount > 0;
  // A refresh never points at a lossy slot: that copy is what it is there to replace.
  const auto referable = [ &tiles, refresh ]( QHash<quint64, qint32>::const_iterator cached )
  {
    return cached != tiles.slotOfHash.constEnd() && !( refresh && tiles.slotLossy.value( cached.value(), false ) );
  };
  QList<int> to_encode;
  QList<bool> moving_of;
  QSet<quint64> queued;
  for( const int index : std::as_const( images ) )
  {
    const quint64 hash = m_damage.tileHash( index );
    if( caching && ( referable( tiles.slotOfHash.constFind( hash ) ) || queued.contains( hash ) ) )
      continue; // in a slot already, or about to be: the same tile twice in one frame goes once
    queued.insert( hash );
    to_encode.append( index );
    moving_of.append( !refresh && m_damage.isMoving( index, now_msecs, m_config.lossyFramesPerSecond ) );
  }
  QList<ScreenShareTileChoice> choices( to_encode.size() );
  const ScreenShareTileClassifier classifier( m_config, m_damage.frame(), m_memo, isVideo() );
  const quint32 codecs = tiles.codecs;
  forEachTile( static_cast<int>( to_encode.size() ), [ & ]( int job )
  {
    const int index = to_encode.at( job );
    choices[ job ] = classifier.choose( m_damage.tileRect( index ), m_damage.tileHash( index ), moving_of.at( job ), refresh, codecs );
  } );

  qsizetype next_choice = 0;
  for( const int index : std::as_const( images ) )
  {
    const quint64 hash = m_damage.tileHash( index );
    bool lossy = false;
    const bool encoded = next_choice < to_encode.size() && to_encode.at( next_choice ) == index;
    const auto cached = caching ? tiles.slotOfHash.constFind( hash ) : tiles.slotOfHash.constEnd();
    if( encoded || !referable( cached ) )
    {
      // Not encoded above only when it was to be referred to: if an earlier tile of this frame took its slot since,
      // it is classified now, on this thread.
      ScreenShareTileChoice choice = encoded ? std::move( choices[ next_choice++ ] )
        : classifier.choose( m_damage.tileRect( index ), hash, !refresh && m_damage.isMoving( index, now_msecs, m_config.lossyFramesPerSecond ), refresh, codecs );
      tally( choice );
      lossy = choice.lossy;
      if( caching )
        choice.operation.slot = takeSlot( tiles, hash, lossy );
      frame.operations.append( choice.operation );
    }
    else
    {
      const qint32 slot = cached.value();
      frame.operations.append( ScreenShareOperation::cacheRef( m_damage.tileRect( index ), slot ) );
      tiles.slotsByUse.removeOne( slot );
      tiles.slotsByUse.append( slot );
      lossy = tiles.slotLossy.value( slot, false ); // a copy of a lossy picture is lossy: it goes back on the refresh list
      ++m_cacheRefs;
    }
    tiles.held[ index ] = hash;
    tiles.lossy[ index ] = lossy;
    tiles.heldSinceMsecs[ index ] = now_msecs;
  }
  return frame;
}

bool ScreenShareEncoder::isInStep( const ScreenShareViewerTiles& tiles ) const
{
  if( m_damage.previousFrame().isNull() || tiles.held.size() != m_damage.tileCount() )
    return false;
  for( int index = 0; index < m_damage.tileCount(); ++index )
  {
    if( tiles.held.at( index ) != m_damage.previousTileHash( index ) )
      return false;
  }
  return true;
}

bool ScreenShareEncoder::hasScroll()
{
  if( m_scrollGeneration != m_damage.generation() )
  {
    m_scrollGeneration = m_damage.generation();
    m_scrollFound = ScreenShareScrollDetector::detect( m_damage.previousFrame(), m_damage.frame(), m_damage.changedArea(), m_config.tileSize,
                                                       m_config.scrollMinRows, &m_scrollBand, &m_scrollDy );
  }
  return m_scrollFound;
}

void ScreenShareEncoder::applyScroll( ScreenShareViewerTiles& tiles, ScreenShareEncodedFrame& frame, qint64 now_msecs )
{
  frame.operations.append( ScreenShareOperation::copy( m_scrollBand.translated( 0, m_scrollDy ), m_scrollBand.topLeft() ) );
  ++m_scrollCopies;
  m_scrollRows += static_cast<quint64>( m_scrollBand.height() );
  const QList<bool> lossy_before = tiles.lossy; // a source tile may be a destination too
  const int tile_size = m_config.tileSize;
  for( int index = 0; index < m_damage.tileCount(); ++index )
  {
    const QRect rect = m_damage.tileRect( index );
    const QRect moved = rect.intersected( m_scrollBand );
    if( moved.isEmpty() )
      continue;
    if( !isEqualAfterScroll( rect ) )
    {
      tiles.held[ index ] = 0; // what the copy left there is not the newest capture: sent below
      continue;
    }
    // Equal: it holds the newest tile now, as faithfully as the tiles the copy took it from.
    bool lossy = lossy_before.at( index );
    const QRect source = moved.translated( 0, m_scrollDy );
    for( int row = source.top() / tile_size; row <= source.bottom() / tile_size; ++row )
    {
      for( int column = source.left() / tile_size; column <= source.right() / tile_size; ++column )
        lossy = lossy || lossy_before.at( row * m_damage.columns() + column );
    }
    tiles.held[ index ] = m_damage.tileHash( index );
    tiles.lossy[ index ] = lossy;
    tiles.heldSinceMsecs[ index ] = now_msecs;
  }
}

bool ScreenShareEncoder::isEqualAfterScroll( const QRect& rect ) const
{
  const QImage& previous = m_damage.previousFrame();
  const QImage& current = m_damage.frame();
  const auto same = [ &previous, &current ]( int x, int y, int width, int previous_y )
  {
    return width <= 0
           || std::memcmp( current.constScanLine( y ) + static_cast<qsizetype>( x ) * 4, previous.constScanLine( previous_y ) + static_cast<qsizetype>( x ) * 4,
                           static_cast<size_t>( width ) * 4 ) == 0;
  };
  for( int y = rect.top(); y <= rect.bottom(); ++y )
  {
    if( y < m_scrollBand.top() || y > m_scrollBand.bottom() )
    {
      if( !same( rect.left(), y, rect.width(), y ) )
        return false;
      continue;
    }
    // Inside the band's rows: the band's columns came from dy rows away, the rest stayed.
    const int band_left = std::max( rect.left(), m_scrollBand.left() );
    const int band_right = std::min( rect.right(), m_scrollBand.right() );
    if( !same( rect.left(), y, band_left - rect.left(), y ) || !same( band_left, y, band_right + 1 - band_left, y + m_scrollDy )
        || !same( band_right + 1, y, rect.right() - band_right, y ) )
      return false;
  }
  return true;
}

void ScreenShareEncoder::tally( const ScreenShareTileChoice& choice )
{
  for( const auto& [ key, bytes ] : choice.encoded )
    remember( key, bytes );
  m_memoHits += static_cast<quint64>( choice.memoHits );
  m_memoMisses += static_cast<quint64>( choice.encoded.size() );
  const auto size = static_cast<quint64>( choice.operation.bytes.size() );
  switch( choice.kind )
  {
  case ScreenShareTileChoice::Kind::Indexed:
    ++m_tilesIndexed;
    m_bytesIndexed += size;
    break;
  case ScreenShareTileChoice::Kind::Png:
    break;
  case ScreenShareTileChoice::Kind::JpegMoving:
    ++m_tilesJpegMoving;
    m_bytesJpeg += size;
    break;
  case ScreenShareTileChoice::Kind::JpegStill:
    ++m_tilesJpegStill;
    m_bytesJpeg += size;
    break;
  case ScreenShareTileChoice::Kind::Webp:
    ++m_tilesWebp;
    m_bytesWebp += size;
    break;
  case ScreenShareTileChoice::Kind::WebpLossy:
    ++m_tilesWebpLossy;
    m_bytesWebp += size;
    break;
  }
}

void ScreenShareEncoder::forEachTile( int jobs, const std::function<void( int job )>& work )
{
  const int threads = std::min( m_threads, jobs / c_tilesPerThreadMin );
  if( threads <= 1 )
  {
    for( int job = 0; job < jobs; ++job )
      work( job );
    return;
  }
  // Each thread, this one included, takes the next job until none is left: a slow tile never holds the others.
  std::atomic<int> next{ 0 };
  QSemaphore done;
  const auto drain = [ &next, jobs, &work ]()
  {
    for( int job = next++; job < jobs; job = next++ )
      work( job );
  };
  for( int helper = 1; helper < threads; ++helper )
  {
    m_pool.start( [ &drain, &done ]()
    {
      drain();
      done.release();
    } );
  }
  drain();
  done.acquire( threads - 1 );
}

void ScreenShareEncoder::remember( const QPair<quint64, quint16>& key, const QByteArray& bytes )
{
  m_memo.insert( key, bytes );
  m_memoOrder.append( key );
  m_memoBytes += bytes.size() + c_memoEntryOverhead;
  while( m_memoBytes > m_config.encodeMemoBytes && !m_memoOrder.isEmpty() )
  {
    const QPair<quint64, quint16> oldest = m_memoOrder.takeFirst();
    m_memoBytes -= m_memo.value( oldest ).size() + c_memoEntryOverhead;
    m_memo.remove( oldest );
  }
}

bool ScreenShareEncoder::isSolid( int index, quint32* color ) const
{
  const QRect rect = m_damage.tileRect( index );
  const QImage& frame = m_damage.frame();
  const quint32 first = reinterpret_cast<const quint32*>( frame.constScanLine( rect.top() ) )[ rect.left() ] | 0xFF000000u;
  for( int y = rect.top(); y <= rect.bottom(); ++y )
  {
    const auto* line = reinterpret_cast<const quint32*>( frame.constScanLine( y ) );
    for( int x = rect.left(); x <= rect.right(); ++x )
    {
      if( ( line[ x ] | 0xFF000000u ) != first )
        return false;
    }
  }
  *color = first;
  return true;
}

qint32 ScreenShareEncoder::takeSlot( ScreenShareViewerTiles& tiles, quint64 hash, bool lossy ) const
{
  qint32 slot = 0;
  const auto own = tiles.slotOfHash.constFind( hash );
  if( own != tiles.slotOfHash.constEnd() )
  {
    slot = own.value(); // a refreshed tile: its slot overwritten, so one hash never names two slots
  }
  else if( tiles.hashOfSlot.size() < tiles.slotCount )
  {
    slot = static_cast<qint32>( tiles.hashOfSlot.size() );
  }
  else
  {
    slot = tiles.slotsByUse.takeFirst();
    tiles.slotOfHash.remove( tiles.hashOfSlot.value( slot ) );
  }
  tiles.slotOfHash.insert( hash, slot );
  tiles.hashOfSlot.insert( slot, hash );
  tiles.slotLossy.insert( slot, lossy );
  tiles.slotsByUse.removeOne( slot );
  tiles.slotsByUse.append( slot );
  return slot;
}

QVariantMap ScreenShareEncoder::stats() const
{
  return {
    { QStringLiteral( "tilesFill" ), static_cast<qulonglong>( m_tilesFill ) },
    { QStringLiteral( "fills" ), static_cast<qulonglong>( m_fills ) },
    { QStringLiteral( "tilesIndexed" ), static_cast<qulonglong>( m_tilesIndexed ) },
    { QStringLiteral( "tilesJpegMoving" ), static_cast<qulonglong>( m_tilesJpegMoving ) },
    { QStringLiteral( "tilesJpegStill" ), static_cast<qulonglong>( m_tilesJpegStill ) },
    { QStringLiteral( "tilesRefreshed" ), static_cast<qulonglong>( m_tilesRefreshed ) },
    { QStringLiteral( "cacheRefs" ), static_cast<qulonglong>( m_cacheRefs ) },
    { QStringLiteral( "memoHits" ), static_cast<qulonglong>( m_memoHits ) },
    { QStringLiteral( "memoMisses" ), static_cast<qulonglong>( m_memoMisses ) },
    { QStringLiteral( "bytesIndexed" ), static_cast<qulonglong>( m_bytesIndexed ) },
    { QStringLiteral( "bytesJpeg" ), static_cast<qulonglong>( m_bytesJpeg ) },
    { QStringLiteral( "tilesWebp" ), static_cast<qulonglong>( m_tilesWebp ) },
    { QStringLiteral( "tilesWebpLossy" ), static_cast<qulonglong>( m_tilesWebpLossy ) },
    { QStringLiteral( "bytesWebp" ), static_cast<qulonglong>( m_bytesWebp ) },
    { QStringLiteral( "keyframes" ), static_cast<qulonglong>( m_keyframes ) },
    { QStringLiteral( "videoFound" ), m_video.isVideo() },
    { QStringLiteral( "videoTiles" ), m_videoTiles },
    { QStringLiteral( "videoSwitches" ), m_video.switchesOn() },
    { QStringLiteral( "scrollCopies" ), static_cast<qulonglong>( m_scrollCopies ) },
    { QStringLiteral( "scrollRows" ), static_cast<qulonglong>( m_scrollRows ) },
    { QStringLiteral( "lastChangedTiles" ), m_damage.lastChangedTiles() },
  };
}
