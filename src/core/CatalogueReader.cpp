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

#include "CatalogueReader.h"
#include "CatalogueIconStore.h"
#include "Ed25519Utils.h"
#include "Log.h"
#include "LogText.h"
#include "PluginSigningKey.h"
#include "SiteRequest.h"
#include "SmartCatalogueCheck.h"

#include <QDir>
#include <QFileInfo>
#include <QHostAddress>
#include <QMetaObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRandomGenerator>
#include <QSaveFile>

#include <algorithm>
#include <chrono>
#include <utility>

namespace
{

constexpr auto c_catalogueName = "catalogue.json";
constexpr auto c_signatureSuffix = ".sig";
constexpr auto c_downloadsFolder = "downloads";
constexpr auto c_iconsFolder = "icons";
constexpr auto c_partSuffix = ".part";

/** The random part added to the first daily read's delay, and to each period, at most. */
constexpr qint64 c_firstJitterMsecs = 60 * 1000;
constexpr qint64 c_periodJitterMsecs = 60 * 60 * 1000;

/** @brief \p bytes written to \p path whole or not at all. */
[[nodiscard]] bool writeWhole( const QString& path, const QByteArray& bytes )
{
  QSaveFile file( path );
  return file.open( QIODevice::WriteOnly ) && file.write( bytes ) == bytes.size() && file.commit();
}

/** @brief At most \p max_bytes of the file at \p path; empty when it cannot be read. */
[[nodiscard]] QByteArray readAtMost( const QString& path, qint64 max_bytes )
{
  QFile file( path );
  return file.open( QIODevice::ReadOnly ) ? file.read( max_bytes ) : QByteArray();
}

} // namespace

CatalogueReader::CatalogueReader( QObject* parent )
  : QObject( parent )
  , m_signingPublicKey( reinterpret_cast<const char*>( c_pluginSigningPublicKey ), static_cast<qsizetype>( sizeof( c_pluginSigningPublicKey ) ) )
  , m_transferTimeoutMsecs( SiteRequest::c_transferTimeoutMsecs )
  , m_dailyTimer( this )
{
  setObjectName( QStringLiteral( "CatalogueReader" ) );
  m_dailyTimer.setSingleShot( true );
  m_dailyTimer.setTimerType( Qt::VeryCoarseTimer );
  connect( &m_dailyTimer, &QTimer::timeout, this, &CatalogueReader::onDailyShot );
  mp_icons = new CatalogueIconStore( [ this ]( const QString& file_name, qint64 max_bytes ) -> QNetworkReply*
  {
    const QUrl url = urlOf( file_name );
    return m_policy.fetches && isSourceAllowed( url ) ? get( url, max_bytes ) : nullptr;
  }, this );
  connect( mp_icons, &CatalogueIconStore::iconsChanged, this, &CatalogueReader::iconsChanged );
}

CatalogueReader::~CatalogueReader()
{
  delete mp_icons; // its transfer is the manager's, a child that goes later
  if( mp_readReply )
  {
    mp_readReply->disconnect( this );
    mp_readReply->abort();
  }
  if( mp_downloadReply )
  {
    mp_downloadReply->disconnect( this );
    mp_downloadReply->abort();
  }
  discardPart();
}

void CatalogueReader::setPolicy( const CataloguePolicy& policy )
{
  m_policy = policy;
  emit policyChanged();
}

void CatalogueReader::setFolder( const QString& folder )
{
  m_folder = folder;
  mp_icons->setFolder( QDir( folder ).filePath( QLatin1String( c_iconsFolder ) ) );
}

void CatalogueReader::setMaxBundleBytes( qint64 max_bytes ) noexcept
{
  m_maxBundleBytes = max_bytes;
}

void CatalogueReader::setHighestSerial( qint64 serial ) noexcept
{
  m_highestSerial = serial;
}

qint64 CatalogueReader::highestSerial() const noexcept
{
  return m_highestSerial;
}

void CatalogueReader::setLastRead( const QDateTime& when )
{
  m_lastRead = when;
}

QDateTime CatalogueReader::lastRead() const
{
  return m_lastRead;
}

bool CatalogueReader::loadKept()
{
  if( !hasCatalogue() )
    return false;

  const QDir folder( m_folder );
  const QString kept_path = folder.filePath( QLatin1String( c_catalogueName ) );
  const QByteArray bytes = readAtMost( kept_path, CatalogueFile::c_maxBytes + 1 );
  const QByteArray signature = readAtMost( kept_path + QLatin1String( c_signatureSuffix ), CatalogueFile::c_maxSignatureBytes + 1 );
  if( bytes.isEmpty() || signature.isEmpty() )
    return false;

  // **Serial 0, deliberately**: this copy is the one already accepted, and
  // a crash between the two writes may leave it one behind the stored serial.
  CatalogueFile::Refusal refusal = CatalogueFile::Refusal::None;
  const CatalogueFile file = CatalogueFile::read( bytes, signature, m_signingPublicKey, 0, m_maxBundleBytes, &refusal );
  if( refusal != CatalogueFile::Refusal::None )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "the kept copy does not verify: left unused";
    return false;
  }
  m_file = file;
  emit entriesChanged();
  mp_icons->loadKept( m_file.entries() );
  return true;
}

const QList<CatalogueEntry>& CatalogueReader::entries() const noexcept
{
  return m_file.entries();
}

QByteArray CatalogueReader::icon( const QString& id ) const
{
  return mp_icons->icon( id );
}

bool CatalogueReader::isFetchingIcons() const noexcept
{
  return mp_icons->isFetching();
}

void CatalogueReader::refresh()
{
  if( mp_readReply )
    return;

  const QUrl url = urlOf( QLatin1String( c_catalogueName ) );
  if( !m_policy.fetches || !isSourceAllowed( url ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "not read:" << ( !hasCatalogue() ? "no catalogue on this platform without a [Catalogue] Source in beebeep.rc" : m_policy.fetches ? "the source is not https" : "[Catalogue] Fetch=off in beebeep.rc" );
    QMetaObject::invokeMethod( this, [ this ]() { emit readFinished( ReadOutcome::Off ); }, Qt::QueuedConnection );
    return;
  }
  mp_readReply = get( url, CatalogueFile::c_maxBytes );
  connect( mp_readReply, &QNetworkReply::finished, this, &CatalogueReader::onFileFinished );
}

void CatalogueReader::setConfig( const UpdateConfig& config ) noexcept
{
  m_config = config;
}

void CatalogueReader::startDailyReads( std::function<CatalogueCheckFacts()> facts )
{
  m_facts = std::move( facts );
  if( !m_dailyTimer.isActive() )
    armDailyRead( true );
}

void CatalogueReader::setDailyDelaysForTesting( int first_msecs, int period_msecs ) noexcept
{
  m_firstForTestingMsecs = first_msecs;
  m_periodForTestingMsecs = period_msecs;
}

void CatalogueReader::armDailyRead( bool first )
{
  const int testing_msecs = first ? m_firstForTestingMsecs : m_periodForTestingMsecs;
  const qint64 delay_msecs = testing_msecs >= 0 ? testing_msecs
                             : first ? qint64( m_config.updateCheckStartDelaySecs ) * 1000 + QRandomGenerator::global()->bounded( c_firstJitterMsecs + 1 )
                             : qint64( m_config.updateCheckPeriodHours ) * 3600 * 1000 + QRandomGenerator::global()->bounded( c_periodJitterMsecs + 1 );
  m_dailyTimer.start( std::chrono::milliseconds( delay_msecs ) );
}

void CatalogueReader::onDailyShot()
{
  if( m_facts && SmartCatalogueCheck::readsNow( m_facts() ) )
    refresh();
  else
    qCDebug( lcCore ) << qPrintable( objectName() ) << "no daily read: nothing to update here, turned off, or read today already";
  armDailyRead( false );
}

bool CatalogueReader::isReading() const noexcept
{
  return !mp_readReply.isNull();
}

void CatalogueReader::download( const QString& id )
{
  const auto refuseLater = [ this, &id ]( DownloadOutcome outcome )
  {
    QMetaObject::invokeMethod( this, [ this, id, outcome ]() { emit downloadFinished( id, outcome, QString() ); }, Qt::QueuedConnection );
  };

  if( mp_downloadReply )
  {
    refuseLater( DownloadOutcome::Busy );
    return;
  }
  const QList<CatalogueEntry>& entries = m_file.entries();
  const auto entry = std::find_if( entries.cbegin(), entries.cend(), [ &id ]( const CatalogueEntry& candidate ) { return candidate.id == id; } );
  if( entry == entries.cend() )
  {
    refuseLater( DownloadOutcome::UnknownEntry );
    return;
  }

  const QUrl url = urlOf( entry->file );
  QDir folder( m_folder );
  if( !m_policy.fetches || !isSourceAllowed( url ) || !folder.mkpath( QLatin1String( c_downloadsFolder ) ) )
  {
    refuseLater( DownloadOutcome::Failed );
    return;
  }
  m_partFile.setFileName( QDir( folder.filePath( QLatin1String( c_downloadsFolder ) ) ).filePath( entry->file + QLatin1String( c_partSuffix ) ) );
  if( !m_partFile.open( QIODevice::WriteOnly | QIODevice::Truncate ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "cannot write" << qPrintable( LogText::ownPath( m_partFile.fileName() ) ) << qPrintable( m_partFile.errorString() );
    refuseLater( DownloadOutcome::Failed );
    return;
  }

  m_downloadEntry = *entry;
  m_partHash.reset();
  m_partBytes = 0;
  m_partOverflowed = false;
  m_cancelling = false;
  mp_downloadReply = get( url, -1 );
  connect( mp_downloadReply, &QNetworkReply::readyRead, this, &CatalogueReader::onDownloadReadyRead );
  connect( mp_downloadReply, &QNetworkReply::finished, this, &CatalogueReader::onDownloadFinished );
}

void CatalogueReader::cancelDownload()
{
  if( !mp_downloadReply )
    return;
  m_cancelling = true;
  mp_downloadReply->abort();
}

bool CatalogueReader::isDownloading() const noexcept
{
  return !mp_downloadReply.isNull();
}

void CatalogueReader::setSigningPublicKeyForTesting( const QByteArray& public_key )
{
  m_signingPublicKey = public_key;
}

void CatalogueReader::setLoopbackForTesting( int transfer_timeout_msecs )
{
  m_loopbackForTesting = true;
  m_transferTimeoutMsecs = transfer_timeout_msecs;
}

QNetworkReply* CatalogueReader::get( const QUrl& url, qint64 max_bytes )
{
  if( mp_manager == nullptr )
  {
    mp_manager = new QNetworkAccessManager( this );
    SiteRequest::prepareManager( *mp_manager, m_loopbackForTesting );
  }
  QNetworkReply* reply = mp_manager->get( SiteRequest::make( url, m_transferTimeoutMsecs ) );
  if( max_bytes >= 0 )
  {
    // At most the file's ceiling, whatever the server says it sends.
    connect( reply, &QNetworkReply::downloadProgress, reply, [ reply, max_bytes ]( qint64 received, qint64 )
    {
      if( received > max_bytes )
        reply->abort();
    } );
  }
  return reply;
}

QUrl CatalogueReader::urlOf( const QString& file_name ) const
{
  QString base = m_policy.source;
  if( !base.endsWith( QLatin1Char( '/' ) ) )
    base += QLatin1Char( '/' );
  return QUrl( base + file_name, QUrl::StrictMode );
}

bool CatalogueReader::isSourceAllowed( const QUrl& url ) const
{
  if( !url.isValid() || url.host().isEmpty() )
    return false;
  if( url.scheme() == QLatin1String( "https" ) )
    return true;
  return m_loopbackForTesting && url.scheme() == QLatin1String( "http" ) && QHostAddress( url.host() ).isLoopback();
}

void CatalogueReader::onFileFinished()
{
  QNetworkReply* reply = std::exchange( mp_readReply, nullptr );
  if( reply == nullptr )
    return;
  reply->deleteLater();

  if( reply->error() != QNetworkReply::NoError )
  {
    finishRead( ReadOutcome::Unreachable, QStringLiteral( "the file could not be read: %1" ).arg( SiteRequest::failureText( *reply ) ) );
    return;
  }
  m_fileBytes = reply->read( CatalogueFile::c_maxBytes + 1 );
  mp_readReply = get( urlOf( QLatin1String( c_catalogueName ) + QLatin1String( c_signatureSuffix ) ), CatalogueFile::c_maxSignatureBytes );
  connect( mp_readReply, &QNetworkReply::finished, this, &CatalogueReader::onSignatureFinished );
}

void CatalogueReader::onSignatureFinished()
{
  QNetworkReply* reply = std::exchange( mp_readReply, nullptr );
  if( reply == nullptr )
    return;
  reply->deleteLater();

  if( reply->error() != QNetworkReply::NoError )
  {
    finishRead( ReadOutcome::Unreachable, QStringLiteral( "the signature could not be read: %1" ).arg( SiteRequest::failureText( *reply ) ) );
    return;
  }

  const QByteArray signature = reply->read( CatalogueFile::c_maxSignatureBytes + 1 );
  const QByteArray file_bytes = std::exchange( m_fileBytes, QByteArray() );
  CatalogueFile::Refusal refusal = CatalogueFile::Refusal::None;
  const CatalogueFile file = CatalogueFile::read( file_bytes, signature, m_signingPublicKey, m_highestSerial, m_maxBundleBytes, &refusal );
  switch( refusal )
  {
  case CatalogueFile::Refusal::None:
    break;
  case CatalogueFile::Refusal::TooLong:
    finishRead( ReadOutcome::Untrusted, QStringLiteral( "the file or its signature is over its ceiling" ) );
    return;
  case CatalogueFile::Refusal::BadSignature:
    qCWarning( lcCore ) << qPrintable( objectName() ) << "the catalogue's signature does not verify:" << qPrintable( QUrl( m_policy.source ).host() );
    emit readFinished( ReadOutcome::Untrusted );
    return;
  case CatalogueFile::Refusal::NotACatalogue:
    qCWarning( lcCore ) << qPrintable( objectName() ) << "a signed file that is not a catalogue:" << qPrintable( QUrl( m_policy.source ).host() );
    emit readFinished( ReadOutcome::Untrusted );
    return;
  case CatalogueFile::Refusal::BadSerial:
  case CatalogueFile::Refusal::OlderSerial:
    qCWarning( lcCore ) << qPrintable( objectName() ) << "the catalogue's serial is refused, below" << m_highestSerial << "or not a number: an older file replayed?";
    emit readFinished( ReadOutcome::Untrusted );
    return;
  }

  // Kept before anything is said: what the screen shows is what the next start finds.
  const QDir folder( m_folder );
  const QString kept_path = folder.filePath( QLatin1String( c_catalogueName ) );
  if( !folder.mkpath( QStringLiteral( "." ) ) || !writeWhole( kept_path + QLatin1String( c_signatureSuffix ), signature ) || !writeWhole( kept_path, file_bytes ) )
    qCWarning( lcCore ) << qPrintable( objectName() ) << "the catalogue could not be kept in" << qPrintable( LogText::ownPath( m_folder ) );

  m_file = file;
  m_highestSerial = file.serial();
  m_lastRead = QDateTime::currentDateTimeUtc();
  qCDebug( lcCore ) << qPrintable( objectName() ) << "catalogue" << file.serial() << "read," << file.entries().size() << "entries";
  emit acceptedRead( m_highestSerial, m_lastRead );
  emit entriesChanged();
  emit readFinished( ReadOutcome::Accepted );
  mp_icons->update( m_file.entries() );
}

void CatalogueReader::finishRead( ReadOutcome outcome, const QString& why )
{
  m_fileBytes.clear();
  qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( why );
  emit readFinished( outcome );
}

void CatalogueReader::onDownloadReadyRead()
{
  if( !mp_downloadReply || m_partOverflowed )
    return;
  const QByteArray bytes = mp_downloadReply->readAll();
  if( m_partBytes + bytes.size() > m_downloadEntry.size )
  {
    m_partOverflowed = true;
    mp_downloadReply->abort();
    return;
  }
  if( m_partFile.write( bytes ) != bytes.size() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "cannot write" << qPrintable( LogText::ownPath( m_partFile.fileName() ) ) << qPrintable( m_partFile.errorString() );
    m_partOverflowed = true;
    mp_downloadReply->abort();
    return;
  }
  m_partHash.addData( bytes );
  m_partBytes += bytes.size();
  emit downloadProgress( m_downloadEntry.id, m_partBytes, m_downloadEntry.size );
}

void CatalogueReader::onDownloadFinished()
{
  if( !mp_downloadReply )
    return;
  if( mp_downloadReply->error() == QNetworkReply::NoError )
    onDownloadReadyRead();

  QNetworkReply* reply = std::exchange( mp_downloadReply, nullptr );
  reply->deleteLater();

  if( m_cancelling )
  {
    finishDownload( DownloadOutcome::Cancelled, QStringLiteral( "cancelled" ) );
    return;
  }
  if( m_partOverflowed )
  {
    finishDownload( DownloadOutcome::Failed, QStringLiteral( "longer than the %1 bytes it lists, or the disk refused it" ).arg( m_downloadEntry.size ) );
    return;
  }
  if( reply->error() != QNetworkReply::NoError )
  {
    finishDownload( DownloadOutcome::Failed, QStringLiteral( "the transfer failed: %1" ).arg( SiteRequest::failureText( *reply ) ) );
    return;
  }
  if( m_partBytes != m_downloadEntry.size )
  {
    finishDownload( DownloadOutcome::Failed, QStringLiteral( "%1 bytes received of %2" ).arg( m_partBytes ).arg( m_downloadEntry.size ) );
    return;
  }
  if( m_partHash.result() != m_downloadEntry.sha256 )
  {
    finishDownload( DownloadOutcome::WrongBytes, QStringLiteral( "its SHA-256 is not the catalogue's" ) );
    return;
  }

  const QString part_path = m_partFile.fileName();
  const QString final_path = QDir( QFileInfo( part_path ).path() ).filePath( m_downloadEntry.file );
  m_partFile.close();
  QFile::remove( final_path );
  if( !QFile::rename( part_path, final_path ) )
  {
    finishDownload( DownloadOutcome::Failed, QStringLiteral( "the file could not be put in place" ) );
    return;
  }
  finishDownload( DownloadOutcome::Verified, QStringLiteral( "verified" ), final_path );
}

void CatalogueReader::finishDownload( DownloadOutcome outcome, const QString& why, const QString& path )
{
  discardPart();
  m_cancelling = false;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "download of" << qPrintable( m_downloadEntry.id ) << "ended:" << qPrintable( why );
  emit downloadFinished( m_downloadEntry.id, outcome, path );
}

void CatalogueReader::discardPart()
{
  if( !m_partFile.isOpen() )
    return;
  m_partFile.close();
  m_partFile.remove();
}
