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

#include "TrayBadgeIcon.h"

#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

#include <algorithm>

namespace
{
/** @brief The disk's diameter, a share of the icon's side: big enough for two digits at 16 px. */
constexpr qreal c_diskShare = 0.62;
/** @brief The small form's disk: 11 px at 16, so two ~9 px digits read; the bee's head and wings stay above it. */
constexpr qreal c_smallDiskShare = 11.0 / 16.0;
/** @brief The largest count written as itself; above, "99+". */
constexpr int c_largestShown = 99;

/**
 * @brief Draws "!" in disk as two white rectangles on whole pixels: a stem, a gap, a dot of the stem's width.
 *
 * **Deliberately shapes, not a glyph**: at 16 px the disk is 10 px wide and
 * a font's "!" is a 1 px stem on a half pixel, smeared over two columns at
 * about 60 % white, its dot touching the stem -- a pink bar, not a mark.
 * Digits are wide enough to read as text; "!" is not, whatever the font.
 */
void drawAttentionMark( QPainter& painter, const QRectF& disk )
{
  const qreal diameter = disk.height();
  const int stroke = std::max( 1, qRound( diameter * 0.18 ) );
  const int stem = std::max( 2, qRound( diameter * 0.40 ) );
  const int gap = std::max( 1, qRound( diameter * 0.10 ) );
  const int left = qRound( disk.center().x() - stroke / 2.0 );
  const int top = qRound( disk.center().y() - ( stem + gap + stroke ) / 2.0 );
  painter.fillRect( QRect( left, top, stroke, stem ), Qt::white );
  painter.fillRect( QRect( left, top + stem + gap, stroke, stroke ), Qt::white );
}
} // anonymous namespace

namespace TrayBadgeIcon
{

QString label( int count, bool attention )
{
  if( count > c_largestShown )
    return QStringLiteral( "99+" );
  if( count > 0 )
    return QString::number( count );
  return attention ? QStringLiteral( "!" ) : QString();
}

QString shownText( const QString& label, int side )
{
  if( side < c_smallFormBelow && label.size() > 2 )
    return QStringLiteral( "+" );
  return label;
}

QFont labelFont( int pixel_size )
{
  QFont font;
  font.setBold( true );
  font.setPixelSize( pixel_size );
  font.setStyleStrategy( QFont::NoSubpixelAntialias );
  return font;
}

QImage draw( const QIcon& base, int side, const QString& label )
{
  QImage image( side, side, QImage::Format_ARGB32_Premultiplied );
  image.fill( Qt::transparent );
  QPainter painter( &image );
  painter.setRenderHint( QPainter::Antialiasing );
  painter.drawPixmap( 0, 0, base.pixmap( side, side ) );
  if( label.isEmpty() )
    return image;

  // The disk in the lower right corner, a little wider for "99+": the bee keeps its upper left.
  // The small form: a bigger disk, and more than one digit in a pill as wide as the icon.
  const bool small = side < c_smallFormBelow;
  const qreal diameter = side * ( small ? c_smallDiskShare : c_diskShare );
  qreal width = diameter;
  if( small && label.size() > 1 )
    width = side;
  else if( label.size() > 2 )
    width = std::min<qreal>( side, diameter * 1.35 );
  const QRectF disk( side - width, side - diameter, width, diameter );
  painter.setPen( Qt::NoPen );
  painter.setBrush( c_diskColor );
  painter.drawRoundedRect( disk, diameter / 2, diameter / 2 );

  if( label == QStringLiteral( "!" ) )
  {
    drawAttentionMark( painter, disk );
    return image;
  }

  // Digits a size smaller as they grow, bold so 16 px still reads them; the small form's pill keeps them big.
  // **Filled as a path, never drawn as text**: Qt's Windows font engine drew
  // ClearType fringes into this image even with NoSubpixelAntialias; a path
  // goes through the raster engine's own grey antialiasing on every platform.
  // Centred on its ink and moved by whole pixels, so its edges stay sharp.
  const QString text = shownText( label, side );
  const qreal share = small ? 0.82 : text.size() == 1 ? 0.78 : text.size() == 2 ? 0.66 : 0.56;
  QPainterPath glyphs;
  glyphs.addText( 0, 0, labelFont( std::max( 6, static_cast<int>( diameter * share ) ) ), text );
  const QPointF offset = disk.center() - glyphs.boundingRect().center();
  painter.translate( qRound( offset.x() ), qRound( offset.y() ) );
  painter.fillPath( glyphs, Qt::white );
  return image;
}

QIcon make( const QIcon& base, const QString& label )
{
  if( label.isEmpty() )
    return base;
  QIcon icon;
  for( const int side : c_sides )
    icon.addPixmap( QPixmap::fromImage( draw( base, side, label ) ) );
  return icon;
}

} // namespace TrayBadgeIcon
