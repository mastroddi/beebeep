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


#include "ScreenShareSyntheticSource.h"

#include <QPainter>

#include <cmath>

namespace
{

constexpr QRgb c_desktop = 0xFFF2F2F2;
constexpr QRgb c_titleBar = 0xFF2B5797;
constexpr QRgb c_sidebar = 0xFFDADADA;
constexpr QRgb c_text = 0xFF202020;
constexpr QRgb c_link = 0xFF1A5FB4;
constexpr int c_lineHeight = 20;
constexpr int c_scrollPixelsPerSecond = 40;
constexpr int c_photoPixelsPerSecond = 100;
constexpr int c_caretBlinkMsecs = 500;
constexpr int c_cursorTurnMsecs = 4000;
constexpr double c_pi = 3.14159265358979323846;

/** Lines of "words": dark bars of lengths that repeat with the line's number, the look of a page of text. */
void drawText( QPainter& painter, const QRect& area, int first_line, int offset_y )
{
  painter.save();
  painter.setClipRect( area );
  for( int y = area.top() - offset_y, line = first_line; y < area.bottom(); y += c_lineHeight, ++line )
  {
    int x = area.left() + 8;
    for( int word = 0; word < 12 && x < area.right() - 20; ++word )
    {
      const int length = 18 + ( ( line * 7 + word * 13 ) % 47 );
      painter.fillRect( QRect( x, y + 6, length, 8 ), word % 5 == 3 ? QColor::fromRgb( c_link ) : QColor::fromRgb( c_text ) );
      x += length + 7;
    }
  }
  painter.restore();
}

void drawPhoto( QImage& image, const QRect& rect )
{
  const QRect clipped = rect.intersected( image.rect() );
  for( int y = clipped.top(); y <= clipped.bottom(); ++y )
  {
    auto* line = reinterpret_cast<QRgb*>( image.scanLine( y ) );
    for( int x = clipped.left(); x <= clipped.right(); ++x )
    {
      const int u = x - rect.left();
      const int v = y - rect.top();
      line[ x ] = qRgb( ( u * 255 ) / std::max( 1, rect.width() ), ( v * 255 ) / std::max( 1, rect.height() ), ( ( u + v ) * 3 + ( u * v ) / 7 ) & 0xFF );
    }
  }
}

} // namespace

ScreenShareSyntheticSource::ScreenShareSyntheticSource( const QSize& size, const QString& pattern, Clock clock )
  : m_size( size.expandedTo( QSize( 320, 240 ) ) )
  , m_office( pattern != QLatin1String( "still" ) )
  , m_clock( std::move( clock ) )
{
}

bool ScreenShareSyntheticSource::start( QString* error )
{
  Q_UNUSED( error )
  m_startedAtMsecs = m_clock ? m_clock() : 0;
  m_started = true;
  return true;
}

void ScreenShareSyntheticSource::stop()
{
  m_started = false;
}

QImage ScreenShareSyntheticSource::newestFrame()
{
  if( !m_started )
    return QImage();
  return frameAt( ( m_clock ? m_clock() : 0 ) - m_startedAtMsecs );
}

QImage ScreenShareSyntheticSource::frameAt( qint64 msecs ) const
{
  QImage image( m_size, QImage::Format_RGB32 );
  image.fill( c_desktop );
  QPainter painter( &image );
  const QRect title_bar( 0, 0, m_size.width(), 32 );
  const QRect sidebar( 0, title_bar.bottom() + 1, m_size.width() / 5, m_size.height() - title_bar.height() );
  const QRect page( sidebar.right() + 1, title_bar.bottom() + 1, m_size.width() - sidebar.width(), m_size.height() - title_bar.height() );
  painter.fillRect( title_bar, QColor::fromRgb( c_titleBar ) );
  painter.fillRect( sidebar, QColor::fromRgb( c_sidebar ) );
  drawText( painter, sidebar.adjusted( 0, 8, 0, 0 ), 100, 0 );
  if( !m_office )
  {
    drawText( painter, page.adjusted( 16, 16, -16, -16 ), 0, 0 );
    painter.end();
    return image;
  }
  // The page's upper half still, its lower half a list scrolling up.
  const QRect still_text( page.left() + 16, page.top() + 16, page.width() - 32, page.height() / 2 - 16 );
  const QRect list( page.left() + 16, still_text.bottom() + 1, page.width() - 32, page.bottom() - still_text.bottom() - 16 );
  drawText( painter, still_text, 0, 0 );
  const qint64 scrolled = msecs * c_scrollPixelsPerSecond / 1000;
  drawText( painter, list, 1000 + static_cast<int>( scrolled / c_lineHeight ), static_cast<int>( scrolled % c_lineHeight ) );
  painter.end();
  // A photograph gliding across the upper half, to and fro.
  const QSize photo_size( m_size.width() / 6, m_size.height() / 6 );
  const int travel = std::max( 1, page.width() - photo_size.width() );
  const qint64 position = ( msecs * c_photoPixelsPerSecond / 1000 ) % ( 2 * travel );
  const int x = page.left() + static_cast<int>( position < travel ? position : 2 * travel - position );
  drawPhoto( image, QRect( QPoint( x, page.top() + 40 ), photo_size ) );
  // A caret blinking at the end of the first line.
  if( ( msecs / c_caretBlinkMsecs ) % 2 == 0 )
  {
    QPainter caret( &image );
    caret.fillRect( QRect( still_text.left() + 300, still_text.top() + 4, 2, 14 ), QColor::fromRgb( c_text ) );
  }
  return image;
}

QPoint ScreenShareSyntheticSource::cursorPosition() const
{
  if( !m_started )
    return QPoint( -1, -1 );
  const double angle = 2.0 * c_pi * static_cast<double>( ( ( m_clock ? m_clock() : 0 ) - m_startedAtMsecs ) % c_cursorTurnMsecs ) / c_cursorTurnMsecs;
  const int radius = std::min( m_size.width(), m_size.height() ) / 4;
  return QPoint( m_size.width() / 2 + static_cast<int>( radius * std::cos( angle ) ), m_size.height() / 2 + static_cast<int>( radius * std::sin( angle ) ) );
}

QImage ScreenShareSyntheticSource::cursorShape( QPoint* hot_spot ) const
{
  // An arrow: black with a white edge, its tip the hot spot.
  QImage shape( 12, 19, QImage::Format_ARGB32 );
  shape.fill( Qt::transparent );
  for( int y = 0; y < 19; ++y )
  {
    const int width = std::min( y + 1, 12 );
    for( int x = 0; x < width; ++x )
      shape.setPixel( x, y, ( x == 0 || x == width - 1 || y == 18 ) ? 0xFFFFFFFFu : 0xFF000000u );
  }
  if( hot_spot != nullptr )
    *hot_spot = QPoint( 0, 0 );
  return shape;
}

QString ScreenShareSyntheticSource::title() const
{
  return m_office ? QStringLiteral( "Synthetic office" ) : QStringLiteral( "Synthetic desktop" );
}
