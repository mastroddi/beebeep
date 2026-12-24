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
#include "CataloguePolicy.h"
#include "CatalogueIconProvider.h"
#include "CoreClient.h"

#if defined( BEEBEEP_USE_MINI_APPS )
#include "CatalogueInstaller.h"
#include "CatalogueReader.h"
#include "MiniAppInstaller.h"
#endif

#include <algorithm>

namespace
{

[[nodiscard]] bool hasUpdate( const QVariantMap& entry )
{
  const qint64 installed = entry.value( QStringLiteral( "installedVersion" ) ).toLongLong();
  return installed > 0 && installed < entry.value( QStringLiteral( "version" ) ).toLongLong();
}

} // namespace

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
  connect( mp_reader, &CatalogueReader::iconsChanged, this, &CatalogueController::refreshIcons );
  connect( mp_reader, &CatalogueReader::policyChanged, this, &CatalogueController::refreshInstalled );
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
      setResult( id, result.message.translated(), result.status == MiniAppInstaller::Status::Installed || result.status == MiniAppInstaller::Status::Replaced );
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

int CatalogueController::updateCount() const
{
  return static_cast<int>( std::count_if( m_miniApps.cbegin(), m_miniApps.cend(), []( const QVariant& entry ) { return hasUpdate( entry.toMap() ); } ) );
}

bool CatalogueController::offersMiniApps() const noexcept
{
  return CataloguePolicy::offersMiniApps( CataloguePolicy::platform() );
}

void CatalogueController::takeEntries( const QVariantList& mini_apps )
{
  for( const QVariant& entry : mini_apps )
  {
    if( hasUpdate( entry.toMap() ) )
      m_listedFirst.insert( entry.toMap().value( QStringLiteral( "id" ) ).toString() );
  }
  m_miniApps = mini_apps;
  std::stable_partition( m_miniApps.begin(), m_miniApps.end(), [ this ]( const QVariant& entry ) { return m_listedFirst.contains( entry.toMap().value( QStringLiteral( "id" ) ).toString() ); } );
}

void CatalogueController::open()
{
  // What was updated the last time goes back among the others.
  m_listedFirst.clear();
  takeEntries( QVariantList( m_miniApps ) );
  emit entriesChanged();
  // "... is installed." was news when it happened: from now on the entry's state says it.
  if( m_results.removeIf( []( const QVariantMap::iterator& result ) { return result.value().toMap().value( QStringLiteral( "installed" ) ).toBool(); } ) > 0 )
    emit resultsChanged();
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
  m_client.readCatalogue( mp_reader, language, this, [ this ]( const QVariantList& mini_apps, const QDateTime& last_read, bool available, bool fetches )
  {
    takeEntries( mini_apps );
    m_lastRead = last_read;
    m_available = available;
    m_fetchAllowed = fetches;
    emit entriesChanged();
    emit readStateChanged();
  } );
  refreshIcons(); // an installed Mini App may lend its own
#endif
}

void CatalogueController::refreshIcons()
{
#if defined( BEEBEEP_USE_MINI_APPS )
  if( mp_reader != nullptr )
    m_client.readCatalogueIcons( mp_reader, this, [ this ]( const QHash<QString, QByteArray>& icons ) { setIcons( icons ); } );
#endif
}

void CatalogueController::setIcons( const QHash<QString, QByteArray>& icons )
{
  if( m_iconPngs == icons )
    return;
  m_iconPngs = icons;
  m_icons.clear();
  for( const auto& [id, png] : icons.asKeyValueRange() )
    m_icons.insert( id, CatalogueIconProvider::url( id, png ) );
  emit iconsChanged();
}

void CatalogueController::setEntriesForTesting( const QVariantList& mini_apps, const QDateTime& last_read )
{
  takeEntries( mini_apps );
  m_lastRead = last_read;
  emit entriesChanged();
}

void CatalogueController::setPacksForTesting( const QVariantList& packs )
{
  m_packs = packs;
  emit entriesChanged();
}

void CatalogueController::setAvailableForTesting( bool available, bool fetch_allowed )
{
  m_available = available;
  m_fetchAllowed = fetch_allowed;
  emit readStateChanged();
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

void CatalogueController::setResult( const QString& id, const QString& text, bool installed )
{
  if( text.isEmpty() )
    m_results.remove( id );
  else
    m_results.insert( id, QVariantMap{ { QStringLiteral( "text" ), text }, { QStringLiteral( "installed" ), installed } } );
  emit resultsChanged();
}

void CatalogueController::setProgress( const QString& id, int percent, bool installing )
{
  m_busyId = id;
  m_percent = percent;
  m_installing = installing;
  emit progressChanged();
}
