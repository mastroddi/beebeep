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

// Core's part of the check for a newer BeeBEEP: the version known this run,
// the one the person dismissed. UpdateChecker fetches; SmartUpdateNotice
// decides; the window shows.

#include "Core.h"
#include "PluginHost.h"
#include "SiteRequest.h"
#include "Log.h"
#include "PluginInterface.h"
#include "SmartUpdateNotice.h"

#include <QCoreApplication>
#include <QSettings>

#include <algorithm>

namespace
{

constexpr auto c_dismissedVersionSettingsKey = "Updates/DismissedVersion";
constexpr auto c_serialSettingsKey = "Updates/Serial";
constexpr auto c_floorResetSettingsKey = "Updates/FloorReset";
constexpr auto c_onlineKeyRevokedSettingsKey = "Updates/OnlineKeyRevoked";
constexpr auto c_lastCheckDateSettingsKey = "Updates/LastCheckDate";
constexpr auto c_catalogueSerialSettingsKey = "Catalogue/Serial";
constexpr auto c_catalogueLastReadSettingsKey = "Catalogue/LastRead";

} // namespace

void Core::loadUpdateSettings( const QSettings& settings )
{
  m_dismissedNewerVersion = settings.value( QLatin1String( c_dismissedVersionSettingsKey ) ).toString();
  UpdateTrust trust;
  trust.floor = std::max<qint64>( 0, settings.value( QLatin1String( c_serialSettingsKey ) ).toLongLong() );
  trust.floorReset = std::max<qint64>( 0, settings.value( QLatin1String( c_floorResetSettingsKey ) ).toLongLong() );
  // **Revoked unless plainly not**: a word this build does not write is never read as the trust given back.
  const QVariant revoked = settings.value( QLatin1String( c_onlineKeyRevokedSettingsKey ) );
  trust.onlineKeyRevoked = revoked.isValid() && revoked.toString() != QLatin1String( "false" );
  m_updateChecker.setTrust( trust );
  m_updateChecker.setLastCheckDate( QDate::fromString( settings.value( QLatin1String( c_lastCheckDateSettingsKey ) ).toString(), Qt::ISODate ) );
  m_catalogueReader.setHighestSerial( std::max<qint64>( 0, settings.value( QLatin1String( c_catalogueSerialSettingsKey ) ).toLongLong() ) );
  m_catalogueReader.setLastRead( QDateTime::fromString( settings.value( QLatin1String( c_catalogueLastReadSettingsKey ) ).toString(), Qt::ISODate ) );
}

void Core::startCatalogue( const CataloguePolicy& policy, const QString& folder, const QString& loopback_source )
{
  QMetaObject::invokeMethod( this, [ this, policy, folder, loopback_source ]()
  {
    CataloguePolicy effective = policy;
#if !defined( QT_NO_DEBUG )
    if( !loopback_source.isEmpty() )
    {
      effective.fetches = true;
      effective.source = loopback_source;
      m_catalogueReader.setLoopbackForTesting( SiteRequest::c_transferTimeoutMsecs );
    }
#else
    Q_UNUSED( loopback_source );
#endif
    m_catalogueReader.setPolicy( effective );
    m_catalogueReader.setFolder( folder );
    m_catalogueReader.setMaxBundleBytes( pluginHost().config().bundleMaxBytes );
    (void)m_catalogueReader.loadKept();
    m_catalogueReader.setConfig( m_updateConfig );
    m_catalogueReader.startDailyReads( [ this ]() { return catalogueCheckFacts(); } );
  }, Qt::AutoConnection );
}

CatalogueCheckFacts Core::catalogueCheckFacts()
{
  CatalogueCheckFacts facts;
  facts.catalogueOffered = m_catalogueReader.hasCatalogue() && m_catalogueReader.fetches() && CataloguePolicy::offersMiniApps( CataloguePolicy::platform() );
  facts.updateChecksOn = m_updateChecker.checksAllowed();
  facts.gamesOn = pluginHost().policy().allows( PluginManifest::Category::Game ) && !pluginHost().areGamesTurnedOff();
  const QList<CatalogueEntry>& entries = m_catalogueReader.entries();
  facts.everRead = m_catalogueReader.lastRead().isValid();
  facts.listKnown = !entries.isEmpty();
  facts.listedInstalled = std::any_of( entries.cbegin(), entries.cend(), [ this ]( const CatalogueEntry& entry ) { return pluginHost().miniAppVersion( entry.id ) > 0; } );
  const QList<PluginInterface*> registered = pluginHost().registeredPlugins();
  facts.miniAppInstalled = std::any_of( registered.cbegin(), registered.cend(), [ this ]( const PluginInterface* plugin ) { return pluginHost().miniAppVersion( plugin->manifest().id ) > 0; } );
  facts.today = m_clockGuard.isClamped() ? QDate() : m_clockGuard.now().date();
  facts.lastReadDay = m_catalogueReader.lastRead().toLocalTime().date();
  return facts;
}

void Core::onCatalogueAccepted( qint64 serial, const QDateTime& when )
{
  QSettings* settings = writableSettings();
  if( !settings )
    return;
  settings->setValue( QLatin1String( c_catalogueSerialSettingsKey ), serial );
  settings->setValue( QLatin1String( c_catalogueLastReadSettingsKey ), when.toString( Qt::ISODate ) );
}

void Core::startUpdateChecks( const UpdatePolicy& policy )
{
  QMetaObject::invokeMethod( this, [ this, policy ]()
  {
    m_updateChecker.setPolicy( policy );
    m_updateChecker.setConfig( m_updateConfig );
    m_updateChecker.start();
  }, Qt::AutoConnection );
}

void Core::setUpdateConfig( const UpdateConfig& update_config )
{
  m_updateConfig = update_config;
  m_catalogueReader.setConfig( m_updateConfig );
  m_updateChecker.setConfig( m_updateConfig );
}

void Core::onUpdateFileAccepted( qint64 serial, const QString& version, const QString& page )
{
  if( QSettings* settings = writableSettings() )
    settings->setValue( QLatin1String( c_serialSettingsKey ), serial );
  if( !version.isEmpty() )
    noteNewerVersion( version, page );
}

void Core::onUpdateTrustChanged( qint64 floor_reset, bool online_key_revoked )
{
  QSettings* settings = writableSettings();
  if( settings )
  {
    settings->setValue( QLatin1String( c_floorResetSettingsKey ), floor_reset );
    settings->setValue( QLatin1String( c_onlineKeyRevokedSettingsKey ), online_key_revoked ? QStringLiteral( "true" ) : QStringLiteral( "false" ) );
  }

  // **The offline key's word forgets the dismissal**: a floor reset or a
  // revocation says the online key published what it should not have,
  // and the version dismissed may be one of those.
  if( m_dismissedNewerVersion.isEmpty() )
    return;
  m_dismissedNewerVersion.clear();
  if( settings )
    settings->remove( QLatin1String( c_dismissedVersionSettingsKey ) );
  emit newerVersionChanged();
}

void Core::onUpdateCheckDateChanged( const QDate& date )
{
  if( QSettings* settings = writableSettings() )
    settings->setValue( QLatin1String( c_lastCheckDateSettingsKey ), date.toString( Qt::ISODate ) );
}

void Core::noteNewerVersion( const QString& version, const QString& page )
{
  if( !SmartUpdateNotice::offers( version, QCoreApplication::applicationVersion() ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "BeeBEEP" << version << "is not offered to this build's" << QCoreApplication::applicationVersion() << "-- not newer, or a beta to a stable version";
    return;
  }
  if( version == m_newerVersion && page == m_newerVersionPage )
    return;

  m_newerVersion = version;
  m_newerVersionPage = page;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "BeeBEEP" << version << "is available at" << page;
  emit newerVersionChanged();
}

void Core::dismissNewerVersion()
{
  if( m_newerVersion.isEmpty() || m_newerVersion == m_dismissedNewerVersion )
    return;

  m_dismissedNewerVersion = m_newerVersion;
  if( QSettings* settings = writableSettings() )
    settings->setValue( QLatin1String( c_dismissedVersionSettingsKey ), m_dismissedNewerVersion );
  emit newerVersionChanged();
}

const QString& Core::newerVersion() const noexcept
{
  return m_newerVersion;
}

const QString& Core::newerVersionPage() const noexcept
{
  return m_newerVersionPage;
}

bool Core::showsNewerVersionBanner() const
{
  return SmartUpdateNotice::showsBanner( m_newerVersion, m_dismissedNewerVersion );
}
