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

#include "CatalogueController.h"
#include "CoreClient.h"

#if defined( BEEBEEP_USE_MINI_APPS )
#include "CatalogueInstaller.h"
#include "CatalogueReader.h"
#include "MiniAppInstaller.h"
#endif

CatalogueController::CatalogueController( CoreClient& client, QObject* parent )
  : QObject( parent )
  , m_client( client )
{
  setObjectName( QStringLiteral( "CatalogueController" ) );
}

void CatalogueController::setBackend( CatalogueReader* reader, CatalogueInstaller* installer )
{
#if defined( BEEBEEP_USE_MINI_APPS )
  mp_reader = reader;
  mp_installer = installer;
  if( mp_reader == nullptr )
    return;

  connect( mp_reader, &CatalogueReader::entriesChanged, this, &CatalogueController::refreshInstalled );
  connect( mp_reader, &CatalogueReader::readFinished, this, [ this ]( CatalogueReader::ReadOutcome outcome )
  {
    switch( outcome )
    {
    case CatalogueReader::ReadOutcome::Accepted: setReadState( QStringLiteral( "ok" ) ); break;
    case CatalogueReader::ReadOutcome::Unreachable: setReadState( QStringLiteral( "unreachable" ) ); break;
    case CatalogueReader::ReadOutcome::Untrusted: setReadState( QStringLiteral( "untrusted" ) ); break;
    case CatalogueReader::ReadOutcome::Off: setReadState( QStringLiteral( "off" ) ); break;
    }
  } );
  connect( mp_reader, &CatalogueReader::downloadProgress, this, [ this ]( const QString& id, qint64 received, qint64 total )
  {
    setProgress( id, total > 0 ? static_cast<int>( received * 100 / total ) : 0, false );
  } );
  connect( mp_reader, &CatalogueReader::downloadFinished, this, [ this ]( const QString& id, CatalogueReader::DownloadOutcome outcome, const QString& )
  {
    if( outcome == CatalogueReader::DownloadOutcome::Verified && id == m_busyId )
      setProgress( id, 100, true );
  } );
  if( mp_installer != nullptr )
  {
    connect( mp_installer, &CatalogueInstaller::finished, this, [ this ]( const QString& id, const MiniAppInstaller::Result& result )
    {
      const QString text = result.message.translated();
      if( text.isEmpty() )
        m_results.remove( id );
      else
        m_results.insert( id, text );
      emit resultsChanged();
      setProgress( QString(), 0, false );
      refreshInstalled();
    } );
  }
  refreshInstalled();
#else
  Q_UNUSED( reader )
  Q_UNUSED( installer )
#endif
}

void CatalogueController::open()
{
#if defined( BEEBEEP_USE_MINI_APPS )
  if( mp_reader == nullptr || m_readState == QLatin1String( "reading" ) )
    return;
  setReadState( QStringLiteral( "reading" ) );
  CatalogueReader* reader = mp_reader;
  m_client.postToCatalogue( [ reader ]() { reader->refresh(); } );
#endif
}

void CatalogueController::install( const QString& id )
{
  emit installRequested( id );
#if defined( BEEBEEP_USE_MINI_APPS )
  if( mp_installer == nullptr || !m_busyId.isEmpty() )
    return;
  m_results.remove( id );
  emit resultsChanged();
  setProgress( id, 0, false );
  CatalogueInstaller* installer = mp_installer;
  m_client.postToCatalogue( [ installer, id ]() { installer->install( id ); } );
#endif
}

void CatalogueController::cancel()
{
#if defined( BEEBEEP_USE_MINI_APPS )
  if( CatalogueInstaller* installer = mp_installer )
    m_client.postToCatalogue( [ installer ]() { installer->cancel(); } );
#endif
}

void CatalogueController::refreshInstalled()
{
#if defined( BEEBEEP_USE_MINI_APPS )
  if( mp_reader == nullptr )
    return;
  const QString language = mp_installer != nullptr ? mp_installer->language() : QString();
  m_client.readCatalogue( mp_reader, language, this, [ this ]( const QVariantList& mini_apps, const QDateTime& last_read, bool fetches )
  {
    m_miniApps = mini_apps;
    m_lastRead = last_read;
    m_fetchAllowed = fetches;
    emit entriesChanged();
    emit readStateChanged();
  } );
#endif
}

void CatalogueController::setEntriesForTesting( const QVariantList& mini_apps, const QDateTime& last_read )
{
  m_miniApps = mini_apps;
  m_lastRead = last_read;
  emit entriesChanged();
}

void CatalogueController::setReadStateForTesting( const QString& state )
{
  setReadState( state );
}

void CatalogueController::setReadState( const QString& state )
{
  if( m_readState == state )
    return;
  m_readState = state;
  emit readStateChanged();
}

void CatalogueController::setProgress( const QString& id, int percent, bool installing )
{
  m_busyId = id;
  m_percent = percent;
  m_installing = installing;
  emit progressChanged();
}
