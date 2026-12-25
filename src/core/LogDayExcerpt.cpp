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

#include "LogDayExcerpt.h"
#include "LogText.h"
#include "PanicLogCategories.h"

#include <QFile>
#include <QSet>

#include <algorithm>

namespace
{
constexpr qint64 c_maxPieceBytes = 64 * 1024;    // a longer line is taken in parts, so that one alone never fills the memory
constexpr qint64 c_maxStartBytes = 256 * 1024;   // the first lines of a run, at most
constexpr qint64 c_startShare = 8;               // and never more than this part of the size asked for
constexpr qint64 c_marksBytes = 512;             // kept free for the lines saying what is missing
constexpr qsizetype c_levelAt = 13;              // "HH:mm:ss.zzz [LEVEL] category: text", as Log writes it
constexpr qsizetype c_categoryAt = 21;

bool holdsAt( const QByteArray& line, qsizetype at, QByteArrayView text ) noexcept
{
  return line.size() >= at + text.size() && QByteArrayView( line ).sliced( at, text.size() ) == text;
}
}

LogDayExcerpt::LogDayExcerpt( const QString& path, qint64 max_bytes )
  : m_maxBytes( qMax<qint64>( 0, max_bytes ) )
{
  QFile file( path );
  if( !file.open( QIODevice::ReadOnly ) )
    return;

  const qint64 size = file.size(); // today's log goes on growing meanwhile
  QByteArray buffer( c_maxPieceBytes + 1, Qt::Uninitialized );
  qint64 bytes_read = 0;
  qint64 day_start_bytes = 0;
  qint64 run_start_bytes = 0;
  bool line_begins = true;
  bool is_address_cut = false;
  Kind kind = Ours;
  while( bytes_read < size )
  {
    // One more than wanted: QIODevice counts in the size the zero it writes at the end.
    const qint64 read = file.readLine( buffer.data(), qMin( c_maxPieceBytes, size - bytes_read ) + 1 );
    if( read <= 0 )
      break;
    bytes_read += read;
    // **Copied out, never the QByteArray readLine() returns**: that one keeps the room it was read into, thousands of bytes
    // a line, and a day's lines would hold gigabytes.
    Piece piece{ m_pieceCount, QByteArray( buffer.constData(), read ) };

    if( line_begins )
    {
      is_address_cut = false;
      kind = kindOf( piece.bytes );
      if( kind == LeftOut )
        ++m_leftOutLines;
      if( isRunHeader( piece.bytes ) )
      {
        m_lastRunStart.clear();
        run_start_bytes = 0;
      }
    }
    line_begins = piece.bytes.endsWith( '\n' );
    if( kind == LeftOut )
      continue; // every part of a long one: it has no place in the file's order, so no hole is told either
    // The log hides these addresses as it writes them; a version that did not yet may have written this one.
    if( is_address_cut )
      piece.bytes = line_begins ? QByteArrayLiteral( "\n" ) : QByteArray(); // the address goes on through the whole line
    else if( const QByteArray hidden = LogText::addressesHidden( piece.bytes ); hidden != piece.bytes )
    {
      piece.bytes = hidden;
      is_address_cut = true;
    }
    if( piece.bytes.isEmpty() )
      continue;
    ++m_pieceCount;
    m_size += piece.bytes.size();

    if( day_start_bytes < c_maxStartBytes )
    {
      m_dayStart.append( piece );
      day_start_bytes += piece.bytes.size();
    }
    if( run_start_bytes < c_maxStartBytes )
    {
      m_lastRunStart.append( piece );
      run_start_bytes += piece.bytes.size();
    }
    keep( kind, piece );
  }
}

QByteArray LogDayExcerpt::text( qint64 max_bytes ) const
{
  const qint64 limit = qMin( max_bytes, m_maxBytes );
  const bool whole = fits( limit );
  QList<Piece> kept;
  if( whole )
  {
    for( const std::deque<Piece>& newest : m_newest )
      kept.append( QList<Piece>( newest.cbegin(), newest.cend() ) );
  }
  else
  {
    qint64 room = qMax<qint64>( 0, limit - c_marksBytes );
    const qint64 start_room = qMin( c_maxStartBytes, room / c_startShare );
    QSet<qint64> taken;
    for( const QList<Piece>* start : { &m_dayStart, &m_lastRunStart } )
    {
      qint64 left = start_room;
      for( const Piece& piece : *start )
      {
        left -= piece.bytes.size();
        if( left < 0 )
          break;
        if( taken.contains( piece.index ) )
          continue;
        taken.insert( piece.index );
        kept.append( piece );
        room -= piece.bytes.size();
      }
    }
    for( const std::deque<Piece>& newest : m_newest )
    {
      for( auto piece = newest.crbegin(); piece != newest.crend(); ++piece )
      {
        if( taken.contains( piece->index ) )
          continue;
        if( piece->bytes.size() > room )
        {
          room = 0; // nothing older, and nothing of a lesser kind: a hole would read as a silence
          break;
        }
        kept.append( *piece );
        room -= piece->bytes.size();
      }
    }
  }
  std::sort( kept.begin(), kept.end(), []( const Piece& a, const Piece& b ) { return a.index < b.index; } );

  QByteArray lines;
  lines.reserve( qMin( m_size, limit ) );
  const auto mark = [ &lines ]( const QByteArray& words )
  {
    if( !lines.isEmpty() && !lines.endsWith( '\n' ) )
      lines += '\n';
    lines += "[support file: " + words + "]\n";
  };
  if( m_leftOutLines > 0 )
    mark( QByteArray::number( m_leftOutLines ) + " lines of Qt's own are left out, which may hold what was on the screen" );
  if( whole )
  {
    for( const Piece& piece : std::as_const( kept ) )
      lines += piece.bytes;
    return lines;
  }

  // From where on nothing is missing, to the end of the day.
  qsizetype whole_from = kept.size();
  for( qint64 index = m_pieceCount; whole_from > 0 && kept.at( whole_from - 1 ).index == index - 1; --index )
    --whole_from;

  qint64 kept_bytes = 0;
  for( const Piece& piece : std::as_const( kept ) )
    kept_bytes += piece.bytes.size();
  mark( QByteArray::number( m_size - kept_bytes ) + " of this day's " + QByteArray::number( m_size )
        + " bytes are left out, BeeBEEP's own the last to go" );
  bool hole_told = false;
  for( qsizetype at = 0; at < kept.size(); ++at )
  {
    const qint64 expected = at == 0 ? 0 : kept.at( at - 1 ).index + 1;
    if( at == whole_from )
      mark( "from here to the end every line is here" );
    else if( !hole_told && kept.at( at ).index != expected )
    {
      mark( "from here lines are missing" );
      hole_told = true;
    }
    lines += kept.at( at ).bytes;
  }
  if( whole_from == kept.size() )
    mark( "the day's last lines are missing" );
  return lines;
}

LogDayExcerpt::Kind LogDayExcerpt::kindOf( const QByteArray& line ) noexcept
{
  if( !holdsAt( line, c_levelAt, "[" ) )
    return Ours;
  // What stands before the first ": " is the category: Log names it on every line, "default" when there is none. Up to 6.0.0
  // a line without one began with its text, which could open like a category: in a log of then the two cannot be told apart,
  // and only a text with a blank in that place is known for one.
  const QByteArrayView message = QByteArrayView( line ).sliced( qMin( c_categoryAt, line.size() ) );
  const QByteArrayView category = message.first( qMax<qsizetype>( 0, message.indexOf( ": " ) ) );
  const bool is_listed = !category.contains( ' ' ) && PanicLogCategories::holds( category );
  if( is_listed && category.startsWith( "beebeep." ) )
    return Ours;
  if( PanicLogCategories::isLeftOutWhole( category ) )
    return LeftOut;
  if( !holdsAt( line, c_levelAt, "[DEBUG]" ) && !holdsAt( line, c_levelAt, "[INFO ]" ) )
    return OtherWarning;
  return is_listed ? OtherChatter : LeftOut;
}

bool LogDayExcerpt::fits( qint64 limit ) const noexcept
{
  return m_size + ( m_leftOutLines > 0 ? c_marksBytes : 0 ) <= limit;
}

bool LogDayExcerpt::isRunHeader( const QByteArray& line )
{
  return holdsAt( line, c_categoryAt, "beebeep.app: " ) && line.contains( ", commit " ) && line.contains( ", package " );
}

void LogDayExcerpt::keep( Kind kind, const Piece& piece )
{
  std::deque<Piece>& newest = m_newest[ kind ];
  qint64& bytes = m_newestBytes[ kind ];
  newest.push_back( piece );
  bytes += piece.bytes.size();
  while( bytes > m_maxBytes && !newest.empty() )
  {
    bytes -= newest.front().bytes.size();
    newest.pop_front();
  }
}
