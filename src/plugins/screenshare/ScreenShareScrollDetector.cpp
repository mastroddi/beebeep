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


#include "ScreenShareScrollDetector.h"

#include <QHash>
#include <QHashFunctions>
#include <QList>

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace
{

/** The bytes of row y of image between x and x + width (Format_RGB32). */
inline const uchar* rowAt( const QImage& image, int x, int y )
{
  return image.constScanLine( y ) + static_cast<qsizetype>( x ) * 4;
}

/** The rows a vote hashes together: a window of them must appear once in its strip of the previous capture to name one displacement. */
constexpr int c_voteRows = 16;
/** A window seen more than once: it votes for nothing. */
constexpr int c_uniqueRow = -1;

} // namespace

bool ScreenShareScrollDetector::detect( const QImage& previous, const QImage& current, const QRect& area, int strip_width, int min_rows,
                                        QRect* destination, int* dy )
{
  if( previous.isNull() || previous.size() != current.size() || strip_width < 1 || min_rows < 1 )
    return false;
  const QRect region = area.intersected( current.rect() );
  if( region.height() < std::max( min_rows + 1, c_voteRows ) || region.width() < 1 )
    return false;

  QList<QRect> strips;
  for( int x = region.left(); x <= region.right(); x += strip_width )
    strips.append( QRect( x, region.top(), std::min( strip_width, region.right() + 1 - x ), region.height() ) );

  // The votes: in each strip, a window of the newest capture's rows equal (by hash) to a window of the previous that is
  // unique there. A window, not a row: the rows of a bar, a table's flat line, big letters repeat, a window's edges do not.
  QHash<int, int> votes;
  QList<size_t> previous_rows( region.height() );
  QList<size_t> current_rows( region.height() );
  const int windows = region.height() - c_voteRows + 1;
  for( const QRect& strip : std::as_const( strips ) )
  {
    const size_t row_bytes = static_cast<size_t>( strip.width() ) * 4;
    for( int row = 0; row < region.height(); ++row )
    {
      previous_rows[ row ] = qHashBits( rowAt( previous, strip.left(), region.top() + row ), row_bytes );
      current_rows[ row ] = qHashBits( rowAt( current, strip.left(), region.top() + row ), row_bytes );
    }
    QHash<size_t, int> previous_windows; // hash -> its first row, or c_uniqueRow when seen twice
    previous_windows.reserve( windows );
    for( int row = 0; row < windows; ++row )
    {
      const size_t hash = qHashBits( previous_rows.constData() + row, sizeof( size_t ) * c_voteRows );
      const auto found = previous_windows.find( hash );
      if( found == previous_windows.end() )
        previous_windows.insert( hash, row );
      else
        found.value() = c_uniqueRow; // seen twice: a blank area, a repeated pattern -- it names no displacement
    }
    for( int row = 0; row < windows; ++row )
    {
      const size_t hash = qHashBits( current_rows.constData() + row, sizeof( size_t ) * c_voteRows );
      const auto found = previous_windows.constFind( hash );
      if( found != previous_windows.constEnd() && found.value() != c_uniqueRow && found.value() != row )
        ++votes[ found.value() - row ];
    }
  }
  int best = 0;
  int best_votes = 0;
  for( auto it = votes.constBegin(); it != votes.constEnd(); ++it )
  {
    if( it.value() > best_votes || ( it.value() == best_votes && std::abs( it.key() ) < std::abs( best ) ) )
    {
      best = it.key();
      best_votes = it.value();
    }
  }
  if( best == 0 || std::abs( best ) > region.height() - min_rows )
    return false;

  // The bytes decide: which strips match at each row, newest( y ) == previous( y + best ), the rows inside both captures' region.
  const int first = best > 0 ? region.top() : region.top() - best;
  const int last = best > 0 ? region.bottom() - best : region.bottom();
  const int rows = last - first + 1;
  const int count = static_cast<int>( strips.size() );
  QList<QList<bool>> match( rows, QList<bool>( count, false ) );
  for( int row = 0; row < rows; ++row )
  {
    const int y = first + row;
    for( int s = 0; s < count; ++s )
    {
      const QRect& strip = strips.at( s );
      match[ row ][ s ] = std::memcmp( rowAt( current, strip.left(), y ), rowAt( previous, strip.left(), y + best ), static_cast<size_t>( strip.width() ) * 4 ) == 0;
    }
  }

  // The largest rectangle of adjacent strips over adjacent rows that all match, at least min_rows high.
  qint64 best_area = 0;
  QRect band;
  QList<bool> all( rows );
  for( int from = 0; from < count; ++from )
  {
    for( int row = 0; row < rows; ++row )
      all[ row ] = true;
    for( int to = from; to < count; ++to )
    {
      const int width = strips.at( to ).right() + 1 - strips.at( from ).left();
      int run = 0;
      for( int row = 0; row <= rows; ++row )
      {
        if( row < rows )
          all[ row ] = all.at( row ) && match.at( row ).at( to );
        if( row < rows && all.at( row ) )
        {
          ++run;
          continue;
        }
        if( run >= min_rows && static_cast<qint64>( run ) * width > best_area )
        {
          best_area = static_cast<qint64>( run ) * width;
          band = QRect( strips.at( from ).left(), first + row - run, width, run );
        }
        run = 0;
      }
    }
  }
  if( band.isEmpty() )
    return false;
  *destination = band;
  *dy = best;
  return true;
}
