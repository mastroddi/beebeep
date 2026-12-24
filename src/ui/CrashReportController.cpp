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

#include "CrashReportController.h"
#include "CoreClient.h"
#include "CrashReportStore.h"
#include "CrashSnapshot.h"
#include "FileReveal.h"
#include "Log.h"
#include "LogText.h"
#include "MailProgram.h"
#include "SupportFile.h"

#include <memory>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QLocale>
#include <QUrlQuery>
#include <QtConcurrent>

namespace
{
constexpr auto c_address = "support@beebeep.net";
constexpr auto c_subject = "[BeeBEEP] crash report"; // the same in every language: it is what we sort the mail by
}

CrashReportController::CrashReportController( CoreClient& core_client, const QString& data_folder, const QString& notice_report_file, QObject* parent )
 : QObject( parent ),
   m_coreClient( core_client ),
   m_dataFolder( data_folder ),
   m_noticeReportFile( notice_report_file ),
   m_showFile( &FileReveal::show ),
   m_openUrl( []( const QUrl& url ) { return ( url.scheme() != QLatin1String( "mailto" ) || MailProgram::isAvailable() ) && QDesktopServices::openUrl( url ); } )
{
  setObjectName( QStringLiteral( "CrashReportController" ) );
  refresh();
}

void CrashReportController::setOpeners( FileShower show_file, UrlOpener open_url )
{
  m_showFile = std::move( show_file );
  m_openUrl = std::move( open_url );
}

QVariantList CrashReportController::reports() const
{
  return m_reports;
}

bool CrashReportController::isBusy() const noexcept
{
  return m_busy;
}

bool CrashReportController::isNoticeShown() const noexcept
{
  return !m_noticeReportFile.isEmpty();
}

bool CrashReportController::noticeHasSnapshot() const
{
  return !m_noticeReportFile.isEmpty() && !CrashSnapshot::fileOf( CrashReportStore::content( m_dataFolder, m_noticeReportFile ) ).isEmpty();
}

QString CrashReportController::address()
{
  return QLatin1String( c_address );
}

QUrl CrashReportController::mailUrl( const QString& file_name )
{
  //: The text of the mail that opens. %1 is the application's name, %2 the file's name.
  const QString body = tr( "Please attach the file %2 to this mail: it is in the folder %1 has just opened. If you remember, tell us what you were doing." )
                         .arg( QCoreApplication::applicationName(), file_name );
  QUrl url( QStringLiteral( "mailto:" ) + QLatin1String( c_address ) );
  QUrlQuery query;
  query.setQueryItems( { { QStringLiteral( "subject" ), QString::fromUtf8( QUrl::toPercentEncoding( QLatin1String( c_subject ) ) ) },
                         { QStringLiteral( "body" ), QString::fromUtf8( QUrl::toPercentEncoding( body ) ) } } );
  url.setQuery( query );
  return url;
}

void CrashReportController::refresh()
{
  QVariantList reports;
  const QLocale locale;
  const QList<CrashReportEntry> entries = CrashReportStore::list( m_dataFolder );
  for( const CrashReportEntry& entry : entries )
  {
    reports.append( QVariantMap{ { QStringLiteral( "fileName" ), entry.fileName },
                                 { QStringLiteral( "when" ), locale.toString( entry.madeAt, QLocale::ShortFormat ) },
                                 { QStringLiteral( "details" ), entry.version },
                                 { QStringLiteral( "kind" ), entry.kind },
                                 { QStringLiteral( "zipName" ), entry.zipPath.isEmpty() ? QString() : QFileInfo( entry.zipPath ).fileName() },
                                 { QStringLiteral( "zipSize" ), entry.zipPath.isEmpty() ? QString() : locale.formattedDataSize( entry.zipBytes ) },
                                 { QStringLiteral( "hasSnapshot" ), entry.hasSnapshot } } );
  }
  m_reports = reports;
  emit reportsChanged();
}

void CrashReportController::send( const QString& report_file_name, bool include_snapshot )
{
  if( m_busy )
    return;
  // The notice's question is answered whichever Send answers it.
  if( report_file_name == m_noticeReportFile )
    dismissNotice();
  setBusy( true );
  m_coreClient.askSupportFacts( this, [ this, report_file_name, include_snapshot ]( const SupportFacts& facts )
  {
    auto* watcher = new QFutureWatcher<QString>( this );
    const QString folder = facts.destinationFolder;
    const auto snapshot_left_out = std::make_shared<bool>( false );
    connect( watcher, &QFutureWatcher<QString>::finished, this, [ this, watcher, folder, report_file_name, include_snapshot, snapshot_left_out ]()
    {
      const QString path = watcher->result();
      watcher->deleteLater();
      setBusy( false );
      if( path.isEmpty() )
      {
        emit failed( QCoreApplication::translate( "SupportController", "The file could not be saved in %1." ).arg( QDir::toNativeSeparators( folder ) ) );
        return;
      }
      qCDebug( lcUi ) << qPrintable( objectName() ) << "made" << qPrintable( LogText::ownPath( path ) );
      // A snapshot that went into the zip leaves its folder: the file the person attaches is its one copy.
      (void)CrashReportStore::recordZip( m_dataFolder, report_file_name, path, include_snapshot && !*snapshot_left_out );
      refresh();
      const QString file_name = QFileInfo( path ).fileName();
      (void)m_showFile( path );
      QStringList sentences;
      if( *snapshot_left_out )
        sentences.append( tr( "The memory snapshot is too large for a mail and stays on this device." ) );
      if( !m_openUrl( mailUrl( file_name ) ) )
      {
        qCWarning( lcUi ) << qPrintable( objectName() ) << "no mail program took the link";
        //: Said after Send when no mail opened. %1 is the file's name.
        sentences.append( tr( "No mail program opened. Copy the address and attach %1 to a mail." ).arg( file_name ) );
      }
      if( sentences.isEmpty() )
        emit fileMade( file_name );
      else
        emit failed( sentences.join( QLatin1Char( ' ' ) ) );
    } );
    SupportFacts crash_facts = facts;
    crash_facts.dataFolder = m_dataFolder; // this run's, whatever the settings say
    crash_facts.logFolder = m_dataFolder;
    watcher->setFuture( QtConcurrent::run( [ crash_facts, report_file_name, include_snapshot, snapshot_left_out ]() { return SupportFile::writeCrashFile( crash_facts, report_file_name, nullptr, include_snapshot, snapshot_left_out.get() ); } ) );
  } );
}

void CrashReportController::sendNoticeReport()
{
  const QString report_file_name = m_noticeReportFile;
  dismissNotice();
  send( report_file_name );
}

void CrashReportController::dismissNotice()
{
  if( m_noticeReportFile.isEmpty() )
    return;
  m_noticeReportFile.clear();
  emit noticeShownChanged();
}

void CrashReportController::deleteReport( const QString& report_file_name )
{
  if( !CrashReportStore::remove( m_dataFolder, report_file_name ) )
    qCWarning( lcUi ) << qPrintable( objectName() ) << "could not remove" << qPrintable( report_file_name );
  refresh();
}

void CrashReportController::openFolder()
{
  // What Send saved last, selected in its own folder: the file the person has to attach.
  QString latest_zip;
  QDateTime latest_time;
  const QList<CrashReportEntry> entries = CrashReportStore::list( m_dataFolder );
  for( const CrashReportEntry& entry : entries )
  {
    const QDateTime made_at = entry.zipPath.isEmpty() ? QDateTime() : QFileInfo( entry.zipPath ).lastModified();
    if( made_at.isValid() && ( latest_zip.isEmpty() || made_at > latest_time ) )
    {
      latest_zip = entry.zipPath;
      latest_time = made_at;
    }
  }
  if( !latest_zip.isEmpty() )
  {
    if( !m_showFile( latest_zip ) )
      qCWarning( lcUi ) << qPrintable( objectName() ) << "could not show" << qPrintable( LogText::ownPath( latest_zip ) );
    return;
  }

  const QString folder = CrashReportStore::folder( m_dataFolder );
  if( !QDir().mkpath( folder ) || !m_openUrl( QUrl::fromLocalFile( folder ) ) )
    qCWarning( lcUi ) << qPrintable( objectName() ) << "could not open" << qPrintable( LogText::ownPath( folder ) );
}

void CrashReportController::setBusy( bool busy )
{
  if( m_busy == busy )
    return;
  m_busy = busy;
  emit busyChanged();
}
