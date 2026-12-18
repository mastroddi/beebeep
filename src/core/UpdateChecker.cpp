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

#include "UpdateChecker.h"
#include "Ed25519Utils.h"
#include "InstallationPackage.h"
#include "Log.h"
#include "PluginSigningKey.h"
#include "ReleaseFile.h"
#include "SiteRequest.h"
#include "SmartUpdateNotice.h"
#include "SmartUpdateTrust.h"
#include "UpdateCheckFacts.h"
#include "UpdateFileSignatures.h"
#include "UpdateOfflineKey.h"

#include <QHostAddress>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrlQuery>
#include <QRandomGenerator>

#include <chrono>
#include <utility>

namespace
{

/** The random part added to the first check's delay, at most. */
constexpr qint64 c_startJitterMsecs = 60 * 1000;
/** The random part added to each period, at most. */
constexpr qint64 c_periodJitterMsecs = 60 * 60 * 1000;
/** The signature's file, appended to the source's URL. */
constexpr auto c_signatureSuffix = ".sig";

} // namespace

UpdateChecker::UpdateChecker( QObject* parent )
  : QObject( parent )
  , m_today( []() { return QDate::currentDate(); } )
  , m_onlinePublicKey( reinterpret_cast<const char*>( c_pluginSigningPublicKey ), static_cast<qsizetype>( sizeof( c_pluginSigningPublicKey ) ) )
  , m_offlinePublicKey( reinterpret_cast<const char*>( c_updateOfflinePublicKey ), static_cast<qsizetype>( sizeof( c_updateOfflinePublicKey ) ) )
  , m_timer( this )
{
  setObjectName( QStringLiteral( "UpdateChecker" ) );
  m_timer.setSingleShot( true );
  m_timer.setTimerType( Qt::VeryCoarseTimer );
  connect( &m_timer, &QTimer::timeout, this, &UpdateChecker::onTimerShot );
}

UpdateChecker::~UpdateChecker()
{
  if( mp_reply )
    mp_reply->abort();
}

bool UpdateChecker::checksOn( const QString& platform, const QString& package )
{
  if( platform == QLatin1String( "ios" ) )
    return false;
  if( platform == QLatin1String( "android" ) )
    return package == QLatin1String( "apk" );
  return true;
}

void UpdateChecker::setPolicy( const UpdatePolicy& policy )
{
  m_policy = policy;
}

void UpdateChecker::setConfig( const UpdateConfig& config )
{
  m_config = config;
}

void UpdateChecker::setTrust( const UpdateTrust& trust ) noexcept
{
  m_trust = trust;
}

const UpdateTrust& UpdateChecker::trust() const noexcept
{
  return m_trust;
}

qint64 UpdateChecker::highestSerial() const noexcept
{
  return m_trust.floor;
}

void UpdateChecker::setLastCheckDate( const QDate& date ) noexcept
{
  m_lastCheckDate = date;
}

QDate UpdateChecker::lastCheckDate() const noexcept
{
  return m_lastCheckDate;
}

void UpdateChecker::setTodayFunction( std::function<QDate()> today )
{
  m_today = std::move( today );
}

void UpdateChecker::start()
{
  if( m_running )
    return;
  if( const QString package = InstallationPackage::detect(); !checksOn( ReleaseFile::platformName(), package ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "no check for this package:" << qPrintable( package );
    return;
  }
  if( !m_policy.checks )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "no check: [Updates] Check=off in beebeep.rc";
    return;
  }
  m_running = true;
  arm( true );
}

void UpdateChecker::stop()
{
  m_running = false;
  m_timer.stop();
  if( mp_reply )
  {
    QNetworkReply* reply = mp_reply;
    mp_reply = nullptr;
    reply->disconnect( this );
    reply->abort();
    reply->deleteLater();
  }
  m_fileBytes.clear();
}

bool UpdateChecker::isRunning() const noexcept
{
  return m_running;
}

void UpdateChecker::checkNow()
{
  if( !m_running || mp_reply )
    return;

  QUrl url( m_policy.source, QUrl::StrictMode );
  if( !isSourceAllowed( url ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "the source is not https:" << qPrintable( QUrl( m_policy.source ).host() );
    emit checkFinished( false );
    return;
  }
  // The file's request alone tells the six facts (the signature's is not counted), after any query the source has.
  QUrlQuery query( url );
  for( const auto& [ key, value ] : UpdateCheckFacts::ofThisInstallation( m_interfaceLanguage ).toQuery().queryItems() )
    query.addQueryItem( key, value );
  url.setQuery( query );
  mp_reply = get( url );
  connect( mp_reply, &QNetworkReply::finished, this, &UpdateChecker::onFileFinished );
}

void UpdateChecker::setInterfaceLanguage( const QString& translation_language )
{
  m_interfaceLanguage = translation_language;
}

void UpdateChecker::setSigningPublicKeysForTesting( const QByteArray& online_key, const QByteArray& offline_key )
{
  m_onlinePublicKey = online_key;
  m_offlinePublicKey = offline_key;
}

void UpdateChecker::setLoopbackForTesting( int transfer_timeout_msecs )
{
  m_loopbackForTesting = true;
  m_transferTimeoutMsecs = transfer_timeout_msecs;
}

void UpdateChecker::setStartDelayForTesting( int msecs ) noexcept
{
  m_startDelayForTestingMsecs = msecs;
}

void UpdateChecker::setPeriodForTesting( int msecs ) noexcept
{
  m_periodForTestingMsecs = msecs;
}

void UpdateChecker::arm( bool first )
{
  if( !m_running )
    return;

  qint64 delay_msecs = 0;
  if( first )
  {
    delay_msecs = m_startDelayForTestingMsecs >= 0 ? m_startDelayForTestingMsecs
                : qint64( m_config.updateCheckStartDelaySecs ) * 1000 + QRandomGenerator::global()->bounded( c_startJitterMsecs + 1 );
  }
  else
  {
    delay_msecs = m_periodForTestingMsecs >= 0 ? m_periodForTestingMsecs
                : qint64( m_config.updateCheckPeriodHours ) * 3600 * 1000 + QRandomGenerator::global()->bounded( c_periodJitterMsecs + 1 );
  }
  m_timer.start( std::chrono::milliseconds( delay_msecs ) );
}

QNetworkReply* UpdateChecker::get( const QUrl& url )
{
  if( mp_manager == nullptr )
  {
    mp_manager = new QNetworkAccessManager( this );
    SiteRequest::prepareManager( *mp_manager, m_loopbackForTesting );
  }

  QNetworkRequest request = SiteRequest::make( url, m_transferTimeoutMsecs );

  QNetworkReply* reply = mp_manager->get( request );
  // At most the file's ceiling, whatever the server says it sends.
  connect( reply, &QNetworkReply::downloadProgress, reply, [ reply ]( qint64 received, qint64 )
  {
    if( received > ReleaseFile::c_maxBytes )
      reply->abort();
  } );
  return reply;
}

void UpdateChecker::onTimerShot()
{
  if( SmartUpdateNotice::checksToday( m_lastCheckDate, m_today() ) )
    checkNow();
  else
    qCDebug( lcCore ) << qPrintable( objectName() ) << "no check: today had one already";
  arm( false );
}

void UpdateChecker::noteServerAnswered( const QNetworkReply* reply )
{
  if( !reply->attribute( QNetworkRequest::HttpStatusCodeAttribute ).isValid() )
    return;
  const QDate today = m_today();
  if( !today.isValid() || today == m_lastCheckDate )
    return;
  m_lastCheckDate = today;
  emit lastCheckDateChanged( today );
}

void UpdateChecker::onFileFinished()
{
  QNetworkReply* reply = mp_reply;
  mp_reply = nullptr;
  if( reply == nullptr )
    return;
  reply->deleteLater();

  noteServerAnswered( reply );
  if( reply->error() != QNetworkReply::NoError )
  {
    finish( false, QStringLiteral( "the file could not be read: %1" ).arg( SiteRequest::failureText( *reply ) ) );
    return;
  }
  m_fileBytes = reply->read( ReleaseFile::c_maxBytes + 1 );
  if( m_fileBytes.size() > ReleaseFile::c_maxBytes )
  {
    finish( false, QStringLiteral( "the file is longer than %1 bytes" ).arg( ReleaseFile::c_maxBytes ) );
    return;
  }

  mp_reply = get( QUrl( m_policy.source + QLatin1String( c_signatureSuffix ), QUrl::StrictMode ) );
  connect( mp_reply, &QNetworkReply::finished, this, &UpdateChecker::onSignatureFinished );
}

void UpdateChecker::onSignatureFinished()
{
  QNetworkReply* reply = mp_reply;
  mp_reply = nullptr;
  if( reply == nullptr )
    return;
  reply->deleteLater();

  if( reply->error() != QNetworkReply::NoError )
  {
    finish( false, QStringLiteral( "the signature could not be read: %1" ).arg( SiteRequest::failureText( *reply ) ) );
    return;
  }
  const QByteArray signatures = reply->read( qint64( UpdateFileSignatures::c_maxSignatures ) * Ed25519Utils::c_signatureSize + 1 );
  const QByteArray file_bytes = std::exchange( m_fileBytes, QByteArray() );
  const UpdateFileSigner signer = UpdateFileSignatures::verify( file_bytes, signatures, m_onlinePublicKey, m_offlinePublicKey );
  if( signer == UpdateFileSigner::None )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "the file's signature does not verify:" << qPrintable( QUrl( m_policy.source ).host() );
    emit checkFinished( false );
    return;
  }

  bool ok = false;
  const ReleaseFile file = ReleaseFile::fromJson( file_bytes, ReleaseFile::platformName(), &ok );
  if( !ok )
  {
    finish( false, QStringLiteral( "the signed file is not a release file this build reads" ) );
    return;
  }
  const SmartUpdateTrust::Verdict verdict = SmartUpdateTrust::judge( signer, file, m_trust );
  if( !verdict.accepted )
  {
    finish( false, verdict.why );
    return;
  }
  if( !verdict.why.isEmpty() )
    qCWarning( lcCore ) << qPrintable( objectName() ) << "file" << file.serial() << "signed by the offline key:" << qPrintable( verdict.why );

  const bool trust_changed = verdict.next.floorReset != m_trust.floorReset || verdict.next.onlineKeyRevoked != m_trust.onlineKeyRevoked;
  m_trust = verdict.next;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "file" << file.serial() << "read:" << ( file.version().isEmpty() ? QStringLiteral( "no release for this platform" ) : file.version() );
  emit fileAccepted( file.serial(), file.version(), file.page() );
  if( trust_changed )
    emit trustChanged( m_trust.floorReset, m_trust.onlineKeyRevoked );
  emit checkFinished( true );
}

void UpdateChecker::finish( bool accepted, const QString& why )
{
  m_fileBytes.clear();
  qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( why );
  emit checkFinished( accepted );
}

bool UpdateChecker::isSourceAllowed( const QUrl& url ) const
{
  if( !url.isValid() || url.host().isEmpty() )
    return false;
  if( url.scheme() == QLatin1String( "https" ) )
    return true;
  return m_loopbackForTesting && url.scheme() == QLatin1String( "http" ) && QHostAddress( url.host() ).isLoopback();
}
