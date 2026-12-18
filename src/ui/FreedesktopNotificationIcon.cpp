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

#include "FreedesktopNotificationIcon.h"
#include "Log.h"
#include "LogText.h"

#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QPainter>
#include <QStandardPaths>
#include <QSvgRenderer>
#include <QUrl>

namespace
{

/** The logo drawn into the cache: the rich bee, its antennae outlined for a dark notification. */
constexpr auto c_logoResource = ":/icons/beebeep-dark.svg";
/** Its side in pixels: daemons draw 48 to 64, HiDPI twice that. */
constexpr int c_iconSize = 128;
constexpr auto c_filePrefix = "notification-icon-";

/** Where an installed package puts the icon, relative to each data folder. */
constexpr const char* c_themeFiles[] = {
  "icons/hicolor/scalable/apps/beebeep.svg",
  "icons/hicolor/512x512/apps/beebeep.png",
  "icons/hicolor/256x256/apps/beebeep.png",
  "icons/hicolor/128x128/apps/beebeep.png",
  "icons/hicolor/48x48/apps/beebeep.png",
  "pixmaps/beebeep.png",
  "pixmaps/beebeep.svg",
};

} // namespace

void FreedesktopNotificationIcon::apply( bool theme_has_icon, const QString& cached_icon_path, QString& app_icon, QVariantMap& hints )
{
  if( theme_has_icon || cached_icon_path.isEmpty() )
  {
    app_icon = QString::fromLatin1( c_themeName );
    return;
  }
  const QString uri = QUrl::fromLocalFile( cached_icon_path ).toString();
  app_icon = uri;
  hints.insert( QStringLiteral( "image-path" ), uri );
}

bool FreedesktopNotificationIcon::themeHasIcon()
{
  for( const char* file : c_themeFiles )
  {
    if( !QStandardPaths::locate( QStandardPaths::GenericDataLocation, QString::fromLatin1( file ) ).isEmpty() )
      return true;
  }
  return false;
}

QString FreedesktopNotificationIcon::cachedIconPath( const QString& cache_folder, const QString& version )
{
  QDir folder( cache_folder );
  if( !folder.mkpath( QStringLiteral( "." ) ) )
    return QString();

  const QString file_name = QLatin1String( c_filePrefix ) + version + QStringLiteral( ".png" );
  // Another version's file: an upgrade never shows the old logo, nor keeps it.
  for( const QString& other : folder.entryList( { QLatin1String( c_filePrefix ) + QStringLiteral( "*.png" ) }, QDir::Files ) )
  {
    if( other != file_name )
      folder.remove( other );
  }

  const QString path = folder.absoluteFilePath( file_name );
  if( QFileInfo::exists( path ) )
    return path;

  QSvgRenderer renderer( QString::fromLatin1( c_logoResource ) );
  if( !renderer.isValid() )
    return QString();
  QImage image( c_iconSize, c_iconSize, QImage::Format_ARGB32_Premultiplied );
  image.fill( Qt::transparent );
  QPainter painter( &image );
  renderer.render( &painter );
  painter.end();
  if( !image.save( path, "PNG" ) )
  {
    qCWarning( lcUi ) << "FreedesktopNotificationIcon: cannot write" << qPrintable( LogText::ownPath( path ) );
    return QString();
  }
  return path;
}
