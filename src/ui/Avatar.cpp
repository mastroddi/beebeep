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

#include "Avatar.h"
#include "ColorContrast.h"
#include "TextRules.h"

#include <QColor>
#include <QFont>
#include <QFontMetrics>
#include <QGlyphRun>
#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>
#include <QRectF>
#include <QSize>
#include <QStringList>
#include <QSvgRenderer>
#include <QTextBoundaryFinder>
#include <QTextLayout>

#include <algorithm>

namespace
{

constexpr qreal c_startingFontSizeRatio = 0.5;
constexpr qreal c_safeTextWidthRatio = 0.78;
constexpr int c_minFontPointSize = 6;
constexpr int c_fontSizeReductionPixels = 2;
constexpr qreal c_cornerRadiusRatio = 0.20;
/** The people glyph a group with no picture shows, recoloured at runtime. */
constexpr auto c_groupGlyphResource = ":/icons/users-fill.svg";
/** The glyph's side, of the avatar's: a little more than the initials' letters, so that two heads read at 40 pixels. */
constexpr qreal c_groupGlyphSideRatio = 0.55;

/** @brief The first visible character of word that starts with a letter or a digit; empty if none does. */
QString firstLetterOrDigit( const QString& word, qsizetype* end_position = nullptr )
{
  QTextBoundaryFinder finder( QTextBoundaryFinder::Grapheme, word );
  qsizetype start = 0;
  for( qsizetype end = finder.toNextBoundary(); end > 0; start = end, end = finder.toNextBoundary() )
  {
    const QString grapheme = word.mid( start, end - start );
    if( TextRules::startsWithLetterOrDigit( grapheme ) )
    {
      if( end_position != nullptr )
        *end_position = end;
      return grapheme;
    }
  }
  return QString();
}

QColor backgroundColor( const QString& hex_color )
{
  const QColor color( hex_color );
  return color.isValid() ? color : QColor( Qt::gray );
}

QColor contrastingPenColor( const QColor& background )
{
  // By WCAG contrast, not HSL lightness: lightness() > 128 misjudged bright
  // yellows and greens (high luminance, middling lightness) and wrote white
  // initials on them.
  const double luminance = ColorContrast::relativeLuminance( background );
  return ColorContrast::contrastRatio( luminance, 0.0 ) >= ColorContrast::contrastRatio( luminance, 1.0 ) ? QColor( Qt::black ) : QColor( Qt::white );
}

void drawShape( QPainter& painter, const QRectF& avatar_rect, const QColor& background, Avatar::Shape shape )
{
  painter.setPen( Qt::NoPen );
  painter.setBrush( background );

  switch( shape )
  {
  case Avatar::Shape::Square:
    painter.drawRect( avatar_rect );
    break;

  case Avatar::Shape::SquareRounded:
  {
    const qreal corner_radius = avatar_rect.width() * c_cornerRadiusRatio;
    painter.drawRoundedRect( avatar_rect, corner_radius, corner_radius );
    break;
  }

  case Avatar::Shape::Round:
  default:
    painter.drawEllipse( avatar_rect );
    break;
  }
}

QFont fittingFont( const QString& initials, int diameter )
{
  int point_size = std::max( c_minFontPointSize, static_cast<int>( diameter * c_startingFontSizeRatio ) - c_fontSizeReductionPixels );

  QFont font( QGuiApplication::font().family(), point_size, QFont::Bold );
  font.setStyleHint( QFont::SansSerif );

  const qreal safe_text_width = diameter * c_safeTextWidthRatio;
  QFontMetrics metrics( font );
  while( metrics.horizontalAdvance( initials ) > safe_text_width && point_size > c_minFontPointSize )
  {
    font.setPointSize( --point_size );
    metrics = QFontMetrics( font );
  }

  return font;
}

} // anonymous namespace

namespace Avatar
{

QString initials( const QString& display_name, bool take_two_letters )
{
  QStringList firsts;
  QString single_word_second;

  for( const QString& word : display_name.simplified().split( QLatin1Char( ' ' ), Qt::SkipEmptyParts ) )
  {
    qsizetype first_end = 0;
    const QString first = firstLetterOrDigit( word, &first_end );
    if( first.isEmpty() )
      continue;

    if( firsts.isEmpty() )
      single_word_second = firstLetterOrDigit( word.mid( first_end ) );
    firsts.append( first );
    if( firsts.size() == 2 )
      break;
  }

  if( firsts.isEmpty() )
    return QString();
  if( firsts.size() == 2 )
    return ( firsts.at( 0 ) + firsts.at( 1 ) ).toUpper();
  if( take_two_letters && !single_word_second.isEmpty() )
    return firsts.at( 0 ).toUpper() + single_word_second.toLower();
  return firsts.at( 0 ).toUpper();
}

bool isDrawable( const QString& text, const QFont& font )
{
  if( text.isEmpty() )
    return false;

  QTextLayout layout( text, font );
  layout.beginLayout();
  const QTextLine line = layout.createLine();
  layout.endLayout();
  if( !line.isValid() )
    return false;

  const QList<QGlyphRun> runs = layout.glyphRuns();
  if( runs.isEmpty() )
    return false;

  // Glyph index 0 is every font's "missing glyph" box: what Qt falls back
  // to when neither the font nor any fallback has the character.
  for( const QGlyphRun& run : runs )
  {
    const QList<quint32> glyphs = run.glyphIndexes();
    if( glyphs.isEmpty() || glyphs.contains( 0 ) )
      return false;
  }
  return true;
}

QImage generate( const QString& display_name, const QString& background_color_hex, const QSize& size, bool take_two_letters, Shape shape )
{
  if( size.isEmpty() )
    return QImage();

  const int diameter = std::min( size.width(), size.height() );
  const QColor background = backgroundColor( background_color_hex );
  const QString text = initials( display_name, take_two_letters );

  QImage image( size, QImage::Format_ARGB32_Premultiplied );
  image.fill( Qt::transparent );

  QPainter painter( &image );
  painter.setRenderHint( QPainter::Antialiasing );
  painter.setRenderHint( QPainter::TextAntialiasing );

  const QRectF avatar_rect( ( size.width() - diameter ) / 2.0, ( size.height() - diameter ) / 2.0, diameter, diameter );

  drawShape( painter, avatar_rect, background, shape );

  if( !text.isEmpty() )
  {
    const QFont font = fittingFont( text, diameter );
    if( isDrawable( text, font ) )
    {
      painter.setFont( font );
      painter.setPen( contrastingPenColor( background ) );
      painter.drawText( image.rect(), Qt::AlignCenter, text );
    }
  }

  return image;
}

QImage generateGroup( const QString& background_color_hex, const QSize& size, Shape shape )
{
  if( size.isEmpty() )
    return QImage();

  const int diameter = std::min( size.width(), size.height() );
  const QColor background = backgroundColor( background_color_hex );

  QImage image( size, QImage::Format_ARGB32_Premultiplied );
  image.fill( Qt::transparent );
  QPainter painter( &image );
  painter.setRenderHint( QPainter::Antialiasing );
  const QRectF avatar_rect( ( size.width() - diameter ) / 2.0, ( size.height() - diameter ) / 2.0, diameter, diameter );
  drawShape( painter, avatar_rect, background, shape );

  // The glyph is drawn alone, then filled with the pen where it covers: the SVG's own colour never shows.
  const qreal side = diameter * c_groupGlyphSideRatio;
  QImage glyph( QSizeF( side, side ).toSize(), QImage::Format_ARGB32_Premultiplied );
  glyph.fill( Qt::transparent );
  {
    QPainter glyph_painter( &glyph );
    QSvgRenderer renderer( QString::fromLatin1( c_groupGlyphResource ) );
    renderer.render( &glyph_painter );
    glyph_painter.setCompositionMode( QPainter::CompositionMode_SourceIn );
    glyph_painter.fillRect( glyph.rect(), contrastingPenColor( background ) );
  }
  painter.drawImage( QPointF( avatar_rect.center().x() - glyph.width() / 2.0, avatar_rect.center().y() - glyph.height() / 2.0 ), glyph );
  return image;
}

QImage generate( const QImage& source_image, const QSize& size, Shape shape )
{
  if( source_image.isNull() || size.isEmpty() )
    return QImage();

  const int diameter = std::min( size.width(), size.height() );
  if( diameter <= 0 )
    return QImage();

  const QImage scaled = source_image.scaled( QSize( diameter, diameter ),
                                              Qt::KeepAspectRatioByExpanding,
                                              Qt::SmoothTransformation );

  const int crop_x = ( scaled.width() - diameter ) / 2;
  const int crop_y = ( scaled.height() - diameter ) / 2;
  const QImage cropped = scaled.copy( crop_x, crop_y, diameter, diameter );

  QImage result( size, QImage::Format_ARGB32_Premultiplied );
  result.fill( Qt::transparent );

  QPainter painter( &result );
  painter.setRenderHint( QPainter::Antialiasing );
  painter.setRenderHint( QPainter::SmoothPixmapTransform );

  const QRectF avatar_rect( ( size.width() - diameter ) / 2.0, ( size.height() - diameter ) / 2.0, diameter, diameter );

  QPainterPath clip_path;
  switch( shape )
  {
  case Shape::Square:
    clip_path.addRect( avatar_rect );
    break;

  case Shape::SquareRounded:
  {
    const qreal corner_radius = diameter * c_cornerRadiusRatio;
    clip_path.addRoundedRect( avatar_rect, corner_radius, corner_radius );
    break;
  }

  case Shape::Round:
  default:
    clip_path.addEllipse( avatar_rect );
    break;
  }

  painter.setClipPath( clip_path );
  painter.drawImage( avatar_rect, cropped );

  return result;
}

} // namespace Avatar
