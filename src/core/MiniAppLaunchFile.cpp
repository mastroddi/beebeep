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


#include "MiniAppLaunchFile.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QUuid>

namespace
{
const QString c_subfolder = QStringLiteral( "miniapp-launch" );
const QString c_filePrefix = QStringLiteral( "launch-" );
const QString c_fileSuffix = QStringLiteral( ".html" );
} // anonymous namespace

QString MiniAppLaunchFile::launchFolder( const QString& folder )
{
  return QDir( folder ).filePath( c_subfolder );
}

QString MiniAppLaunchFile::html( const QUrl& page_url )
{
  const QString url = QString::fromLatin1( page_url.toEncoded() );
  // A JSON string is a JavaScript string; "<" is escaped so the text can never close the script element.
  QString script_url = QString::fromUtf8( QJsonDocument( QJsonArray{ url } ).toJson( QJsonDocument::Compact ) );
  script_url = script_url.mid( 1, script_url.size() - 2 ).replace( QLatin1Char( '<' ), QStringLiteral( "\\u003c" ) );
  return QStringLiteral( "<!doctype html>\n<html><head><meta charset=\"utf-8\"><title>BeeBEEP</title>"
                         "<script>location.replace(%1);</script></head>"
                         "<body><p><a href=\"%2\">BeeBEEP</a></p></body></html>\n" )
      .arg( script_url, url.toHtmlEscaped() );
}

QString MiniAppLaunchFile::write( const QString& folder, const QUrl& page_url, QString* error )
{
  Q_ASSERT( error );
  error->clear();
  const QString directory = launchFolder( folder );
  if( !QDir().mkpath( directory ) )
  {
    *error = QStringLiteral( "cannot create %1" ).arg( directory );
    return QString();
  }
  QFile::setPermissions( directory, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner );
  const QString path = QDir( directory ).filePath( c_filePrefix + QUuid::createUuid().toString( QUuid::Id128 ) + c_fileSuffix );
  QFile file( path );
  if( !file.open( QIODevice::WriteOnly | QIODevice::NewOnly ) )
  {
    *error = QStringLiteral( "cannot write %1: %2" ).arg( path, file.errorString() );
    return QString();
  }
  file.setPermissions( QFileDevice::ReadOwner | QFileDevice::WriteOwner );
  const QByteArray page = html( page_url ).toUtf8();
  if( file.write( page ) != page.size() )
  {
    *error = QStringLiteral( "cannot write %1: %2" ).arg( path, file.errorString() );
    file.close();
    QFile::remove( path );
    return QString();
  }
  return path;
}

int MiniAppLaunchFile::removeStale( const QString& folder )
{
  const QDir directory( launchFolder( folder ) );
  int removed = 0;
  const QStringList names = directory.entryList( { c_filePrefix + QLatin1Char( '*' ) + c_fileSuffix }, QDir::Files );
  for( const QString& name : names )
  {
    if( QFile::remove( directory.filePath( name ) ) )
      ++removed;
  }
  return removed;
}
