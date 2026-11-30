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

#include "CatalogueInstaller.h"
#include "Log.h"
#include "MiniAppManifest.h"
#include "TranslatableText.h"

#include <QFile>
#include <QMetaObject>

#include <algorithm>
#include <utility>

namespace
{

/** @brief A refusal in \p message, named after \p id. */
[[nodiscard]] MiniAppInstaller::Result refused( const QString& id, const TranslatableText& message )
{
  MiniAppInstaller::Result result;
  result.status = MiniAppInstaller::Status::Refused;
  result.pluginId = id;
  result.message = message;
  return result;
}

} // namespace

CatalogueInstaller::CatalogueInstaller( CatalogueReader& reader, MiniAppInstaller& installer, const QString& language, QObject* parent )
  : QObject( parent )
  , m_reader( reader )
  , m_installer( installer )
  , m_language( language )
{
  setObjectName( QStringLiteral( "CatalogueInstaller" ) );
  connect( &m_reader, &CatalogueReader::downloadFinished, this, &CatalogueInstaller::onDownloadFinished );
  connect( &m_installer, &MiniAppInstaller::installFinished, this, &CatalogueInstaller::onInstallFinished );
}

void CatalogueInstaller::install( const QString& id )
{
  if( isBusy() )
  {
    const MiniAppInstaller::Result busy = refused( id, TranslatableText( "CatalogueInstaller", QT_TRANSLATE_NOOP( "CatalogueInstaller", "Another download is in progress: try again once it is done." ) ) );
    QMetaObject::invokeMethod( this, [ this, id, busy ]() { emit finished( id, busy ); }, Qt::QueuedConnection );
    return;
  }
  m_id = id;
  m_reader.download( id );
}

void CatalogueInstaller::cancel()
{
  if( m_downloadedPath.isEmpty() )
    m_reader.cancelDownload();
}

void CatalogueInstaller::onDownloadFinished( const QString& id, CatalogueReader::DownloadOutcome outcome, const QString& path )
{
  if( id != m_id || !m_downloadedPath.isEmpty() )
    return;

  const auto finish = [ this, &id ]( const TranslatableText& message )
  {
    m_id.clear();
    emit finished( id, refused( id, message ) );
  };
  switch( outcome )
  {
  case CatalogueReader::DownloadOutcome::Verified:
    break;
  case CatalogueReader::DownloadOutcome::WrongBytes:
    finish( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 was not installed: what was downloaded is not the file the catalogue lists. Try again later." ), { nameOf( id ) } ) );
    return;
  case CatalogueReader::DownloadOutcome::Busy:
    finish( TranslatableText( "CatalogueInstaller", QT_TRANSLATE_NOOP( "CatalogueInstaller", "Another download is in progress: try again once it is done." ) ) );
    return;
  case CatalogueReader::DownloadOutcome::Cancelled:
    // The person asked for it: nothing to say.
    finish( TranslatableText() );
    return;
  case CatalogueReader::DownloadOutcome::Failed:
  case CatalogueReader::DownloadOutcome::UnknownEntry:
    finish( TranslatableText( "CatalogueInstaller", QT_TRANSLATE_NOOP( "CatalogueInstaller", "%1 could not be downloaded: try again later." ), { nameOf( id ) } ) );
    return;
  }

  const auto entry = std::ranges::find_if( m_reader.entries(), [ &id ]( const CatalogueEntry& candidate ) { return candidate.id == id; } );
  if( entry == m_reader.entries().end() )
  {
    QFile::remove( path );
    finish( TranslatableText( "CatalogueInstaller", QT_TRANSLATE_NOOP( "CatalogueInstaller", "%1 could not be downloaded: try again later." ), { nameOf( id ) } ) );
    return;
  }
  m_downloadedPath = path;
  m_installer.startInstall( path, entry->id, entry->version );
}

void CatalogueInstaller::onInstallFinished( const MiniAppInstaller::Result& result )
{
  // Another door of the installer may finish while this one downloads: only the install this class started is its own.
  if( m_downloadedPath.isEmpty() )
    return;

  QFile::remove( std::exchange( m_downloadedPath, QString() ) );
  const QString id = std::exchange( m_id, QString() );
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << qPrintable( id ) << "ended:" << qPrintable( result.message.english() );
  emit finished( id, result );
}

QString CatalogueInstaller::nameOf( const QString& id ) const
{
  const auto entry = std::ranges::find_if( m_reader.entries(), [ &id ]( const CatalogueEntry& candidate ) { return candidate.id == id; } );
  return entry == m_reader.entries().end() ? id : MiniAppManifest::pickName( entry->names, m_language );
}
