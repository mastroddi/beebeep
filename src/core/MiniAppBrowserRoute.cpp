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


#include "MiniAppBrowserRoute.h"
#include "Log.h"
#include "MiniAppLaunchFile.h"

#include <QCoreApplication>
#include <QFile>
#include <QMetaObject>
#include <QPointer>
#include <QTimer>

MiniAppBrowserRoute::MiniAppBrowserRoute( const QString& folder, int launch_file_secs, Opener opener, QObject* parent )
  : QObject( parent ),
    m_folder( folder ),
    m_launchFileSecs( launch_file_secs ),
    m_opener( std::move( opener ) )
{
  setObjectName( QStringLiteral( "MiniAppBrowserRoute" ) );
  const int stale = MiniAppLaunchFile::removeStale( m_folder );
  if( stale > 0 )
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "removed" << stale << "launch file(s) an earlier run left";
}

MiniAppBrowserRoute::~MiniAppBrowserRoute()
{
  const QList<QUuid> sessions = m_files.keys();
  for( const QUuid& session_id : sessions )
    discard( session_id );
}

bool MiniAppBrowserRoute::open( const QUuid& session_id, const QUrl& page_url )
{
  if( !m_opener || !page_url.isValid() || page_url.isEmpty() )
    return false;
  discard( session_id ); // a new launch replaces the one before: its token is spent or dead
  QString error;
  const QString path = MiniAppLaunchFile::write( m_folder, page_url, &error );
  if( path.isEmpty() )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "no launch file:" << qPrintable( error );
    return false;
  }
  Entry entry;
  entry.path = path;
  entry.timer = new QTimer( this );
  entry.timer->setSingleShot( true );
  connect( entry.timer, &QTimer::timeout, this, [ this, session_id ]() { discard( session_id ); } );
  entry.timer->start( m_launchFileSecs * 1000 );
  m_files.insert( session_id, entry );
  QMetaObject::invokeMethod( QCoreApplication::instance(), [ opener = m_opener, path, route = QPointer<MiniAppBrowserRoute>( this ), session_id ]()
  {
    if( !route )
      return; // gone, and its files with it: nothing left to open
    if( opener( QUrl::fromLocalFile( path ) ) )
      return;
    QMetaObject::invokeMethod( route.data(), [ route, session_id, path ]() { route->onOpenRefused( session_id, path ); }, Qt::QueuedConnection );
  }, Qt::QueuedConnection );
  return true;
}

void MiniAppBrowserRoute::onOpenRefused( const QUuid& session_id, const QString& path )
{
  const auto it = m_files.constFind( session_id );
  if( it == m_files.constEnd() || it.value().path != path )
    return; // spent, timed out or replaced meanwhile
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "the desktop did not open the launch file";
  discard( session_id );
  emit openRefused( session_id );
}

void MiniAppBrowserRoute::done( const QUuid& session_id )
{
  discard( session_id );
}

void MiniAppBrowserRoute::discard( const QUuid& session_id )
{
  const auto it = m_files.find( session_id );
  if( it == m_files.end() )
    return;
  const Entry entry = it.value();
  m_files.erase( it );
  QFile::remove( entry.path );
  entry.timer->deleteLater(); // may be the timer whose timeout is running now
}
