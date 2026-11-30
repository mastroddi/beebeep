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

#include "IconImageProvider.h"

#include "IconSystemNames.h"
#include "Log.h"

#include <QColor>
#include <QFile>
#include <QPainter>
#include <QSvgRenderer>
#include <QUrl>

namespace
{

constexpr int c_fallbackIconSize = 24;
constexpr auto c_iconResourcePrefix = ":/icons/";

} // anonymous namespace

IconImageProvider::IconImageProvider( std::unique_ptr<SystemSymbolRenderer> symbol_renderer )
 : QQuickImageProvider( QQuickImageProvider::Image ),
   mp_symbolRenderer( std::move( symbol_renderer ) )
{
}

IconImageProvider::~IconImageProvider() = default;

QImage IconImageProvider::systemGlyph( const QString& name, const QSize& target_size )
{
  if( !mp_symbolRenderer )
    return QImage();
  const QString system_name = IconSystemNames::appleSymbolFor( name );
  if( system_name.isEmpty() )
    return QImage();
  QImage glyph = mp_symbolRenderer->render( system_name, target_size );
  if( glyph.isNull() )
  {
    QMutexLocker locker( &m_missesMutex );
    if( !m_loggedMisses.contains( name ) )
    {
      m_loggedMisses.insert( name );
      qCWarning( lcUi ) << "IconImageProvider: the system has no symbol" << system_name << "for icon" << name << "-- drawn from its SVG";
    }
  }
  return glyph;
}

QImage IconImageProvider::requestImage( const QString& id, QSize* size, const QSize& requestedSize )
{
  const QStringList parts = id.split( QLatin1Char( '/' ) );
  const QString name = parts.size() > 0 ? parts.at( 0 ) : QString();
  const QColor color = parts.size() > 1 ? QColor::fromString( QUrl::fromPercentEncoding( parts.at( 1 ).toUtf8() ) ) : QColor();

  const QSize target_size = requestedSize.isValid() && !requestedSize.isEmpty() ? requestedSize : QSize( c_fallbackIconSize, c_fallbackIconSize );
  if( size )
    *size = target_size;

  // name is a bare file stem -- a "/" can't reach here (split above) and
  // ".." is refused so no id can address anything outside :/icons/.
  const QString resource_path = QLatin1String( c_iconResourcePrefix ) + name + QLatin1String( ".svg" );
  if( name.isEmpty() || name.contains( QLatin1String( ".." ) ) || !QFile::exists( resource_path ) )
  {
    qCWarning( lcUi ) << "IconImageProvider: unknown icon" << name;
    return QImage();
  }
  if( !color.isValid() )
  {
    qCWarning( lcUi ) << "IconImageProvider: invalid color for icon" << name << "--" << ( parts.size() > 1 ? parts.at( 1 ) : QString() );
    return QImage();
  }

  QImage image = systemGlyph( name, target_size );
  if( image.isNull() )
  {
    image = QImage( target_size, QImage::Format_ARGB32_Premultiplied );
    image.fill( Qt::transparent );
    QSvgRenderer renderer( resource_path );
    QPainter svg_painter( &image );
    svg_painter.setRenderHint( QPainter::Antialiasing );
    renderer.render( &svg_painter );
  }

  QPainter painter( &image );
  // SourceIn keeps the rendered glyph's alpha and replaces its color --
  // every opaque pixel becomes color, anti-aliased edges keep their partial
  // coverage, exactly what Quick Controls' own icon.color tinting does.
  painter.setCompositionMode( QPainter::CompositionMode_SourceIn );
  painter.fillRect( image.rect(), color );

  return image;
}
