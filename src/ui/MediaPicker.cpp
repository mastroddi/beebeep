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


#include "MediaPicker.h"
#include "Log.h"
#include "LogText.h"
#include "MediaPickerBackendInterface.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPointer>
#include <QStandardPaths>
#include <QVariantMap>

MediaPicker::MediaPicker( MediaPickerBackendInterface* backend, const QString& folder, QObject* parent )
  : QObject( parent )
  , mp_backend( backend )
  , m_folder( folder )
{
  setObjectName( QStringLiteral( "MediaPicker" ) );
}

QString MediaPicker::defaultFolder()
{
  return QStandardPaths::writableLocation( QStandardPaths::TempLocation ) + QLatin1String( "/beebeep-media" );
}

QString MediaPicker::freePathFor( const QString& folder, const QString& file_name )
{
  const QDir dir( folder );
  QString path = dir.filePath( file_name );
  if( !QFileInfo::exists( path ) )
    return path;
  const QFileInfo info( file_name );
  const QString suffix = info.suffix().isEmpty() ? QString() : QLatin1Char( '.' ) + info.suffix();
  const QString base = info.suffix().isEmpty() ? file_name : file_name.left( file_name.size() - suffix.size() );
  for( int number = 2; ; ++number )
  {
    path = dir.filePath( QStringLiteral( "%1 (%2)%3" ).arg( base ).arg( number ).arg( suffix ) );
    if( !QFileInfo::exists( path ) )
      return path;
  }
}

bool MediaPicker::isAvailable() const
{
  return mp_backend && mp_backend->isAvailable();
}

void MediaPicker::pick()
{
  start( MediaPickerBackendInterface::Kind::PhotosAndVideos, c_maxItems );
}

void MediaPicker::pickPhoto()
{
  start( MediaPickerBackendInterface::Kind::Photos, 1 );
}

void MediaPicker::start( MediaPickerBackendInterface::Kind kind, int max_items )
{
  if( m_busy || !isAvailable() )
    return;
  const bool photo = kind == MediaPickerBackendInterface::Kind::Photos;
  if( !QDir().mkpath( m_folder ) )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "cannot create" << qPrintable( LogText::path( m_folder ) );
    emit failed( photo ? tr( "The photo could not be added." ) : tr( "The photos and videos could not be added." ) );
    return;
  }
  setBusy( true );
  QPointer<MediaPicker> guard( this );
  mp_backend->pick( kind, max_items, m_folder, [ guard, photo ]( const QList<PickedMedia>& items, const QString& error )
  {
    if( !guard )
      return;
    if( !error.isEmpty() )
      qCWarning( lcUi ) << qPrintable( guard->objectName() ) << items.size() << "item(s) copied --" << error;
    QVariantList list;
    for( const PickedMedia& item : items )
    {
      if( photo && ( item.video || !list.isEmpty() ) )
      {
        // An avatar takes one photo: whatever else a picker let through is not kept.
        guard->discard( item.path );
        guard->discard( item.thumbnailPath );
        continue;
      }
      list.append( QVariantMap { { QStringLiteral( "path" ), item.path },
                                 { QStringLiteral( "thumbnail" ), item.thumbnailPath },
                                 { QStringLiteral( "video" ), item.video } } );
    }
    if( !list.isEmpty() )
    {
      qCDebug( lcUi ) << qPrintable( guard->objectName() ) << list.size() << "item(s) picked";
      emit guard->picked( list );
    }
    if( !error.isEmpty() )
    {
      if( photo )
      {
        if( list.isEmpty() )
          emit guard->failed( tr( "The photo could not be added." ) );
      }
      else
        emit guard->failed( items.isEmpty() ? tr( "The photos and videos could not be added." ) : tr( "Some photos or videos could not be added." ) );
    }
    guard->setBusy( false ); // last: whoever asked has had its answer
  } );
}

void MediaPicker::discard( const QString& path )
{
  if( path.isEmpty() )
    return;
  const QFileInfo file( path );
  if( file.absolutePath() != QFileInfo( m_folder ).absoluteFilePath() )
    return; // never a file outside the folder
  QFile::remove( file.absoluteFilePath() );
}

void MediaPicker::sweep( qint64 older_than_msecs )
{
  const QDateTime now = QDateTime::currentDateTime();
  const QFileInfoList files = QDir( m_folder ).entryInfoList( QDir::Files );
  for( const QFileInfo& file : files )
  {
    if( file.lastModified().msecsTo( now ) > older_than_msecs )
      QFile::remove( file.absoluteFilePath() );
  }
}

void MediaPicker::setBusy( bool busy )
{
  if( m_busy == busy )
    return;
  m_busy = busy;
  emit busyChanged();
}
