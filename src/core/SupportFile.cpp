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


#include "SupportFile.h"
#include "RcFile.h"
#include "CrashReportStore.h"
#include "CrashSnapshot.h"
#include "Log.h"
#include "LogDayExcerpt.h"
#include "SettingsFilePath.h"
#include "SupportRedaction.h"
#include "ZipWriter.h"

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>

#include <algorithm>
#include <vector>

namespace
{
constexpr qint64 c_maxSnapshotBytesRead = 128 * 1024 * 1024; // past this it could not fit a mail however it compressed: never read into memory
constexpr qint64 c_smallestCrashLogBytes = 256 * 1024; // past this a log says too little to be worth carrying: the report goes alone
const QString c_logFilePattern = QStringLiteral( "^beebeep-(\\d{4}-\\d{2}-\\d{2})\\.log$" );

QByteArray jsonBytes( const QJsonObject& object )
{
  return QJsonDocument( SupportRedaction::cleanedJson( object ) ).toJson( QJsonDocument::Indented );
}

struct LogDay
{
  QDate date;
  QString path;
};

// The dated log files from oldest to newest, newest first.
QList<LogDay> logDays( const QString& folder, const QDate& oldest, const QDate& today )
{
  QList<LogDay> days;
  const QRegularExpression pattern( c_logFilePattern );
  const QFileInfoList files = QDir( folder ).entryInfoList( { QStringLiteral( "beebeep-*.log" ) }, QDir::Files );
  for( const QFileInfo& file : files )
  {
    const QRegularExpressionMatch match = pattern.match( file.fileName() );
    if( !match.hasMatch() )
      continue;
    const QDate date = QDate::fromString( match.captured( 1 ), QStringLiteral( "yyyy-MM-dd" ) );
    if( date.isValid() && date >= oldest && date <= today )
      days.append( LogDay{ date, file.absoluteFilePath() } );
  }
  std::sort( days.begin(), days.end(), []( const LogDay& a, const LogDay& b ) { return a.date > b.date; } );
  return days;
}

// The size entries take in a zip, or -1 when no zip could be made of them.
qint64 zippedBytes( const QList<QPair<QString, QByteArray>>& entries, const QDateTime& time )
{
  QByteArray bytes;
  QBuffer buffer( &bytes );
  buffer.open( QIODevice::WriteOnly );
  return ZipWriter::write( buffer, entries, time ) ? bytes.size() : -1;
}
}

QString SupportFile::fileName( const QDateTime& made_at )
{
  return QStringLiteral( "beebeep-support-%1.zip" ).arg( made_at.toString( QStringLiteral( "yyyyMMdd-HHmmss" ) ) );
}

QList<QPair<QString, QByteArray>> SupportFile::entries( const SupportFacts& facts )
{
  QList<QPair<QString, QByteArray>> logs;
  QJsonArray days_cut;
  QJsonArray days_left_out;
  qint64 log_bytes = 0;
  const QDate today = facts.madeAt.date();
  for( const LogDay& day : logDays( facts.logFolder, today.addDays( -( Log::c_logRetentionDays - 1 ) ), today ) )
  {
    const QString day_text = day.date.toString( Qt::ISODate );
    if( !days_left_out.isEmpty() )
    {
      days_left_out.append( day_text ); // past the total once: every older day too, never a hole in the middle
      continue;
    }
    // Told by its size alone: a day left out may be a gigabyte, never read for nothing.
    if( log_bytes + qMin( QFileInfo( day.path ).size(), c_maxLogFileBytes ) > c_maxLogBytes )
    {
      days_left_out.append( day_text );
      continue;
    }
    const LogDayExcerpt excerpt( day.path, c_maxLogFileBytes );
    const QByteArray bytes = excerpt.text( c_maxLogFileBytes );
    if( excerpt.isCutAt( c_maxLogFileBytes ) )
      days_cut.append( day_text );
    log_bytes += bytes.size();
    logs.append( { QStringLiteral( "logs/" ) + QFileInfo( day.path ).fileName(), bytes } );
  }

  QJsonObject about = facts.about;
  about.insert( "logDaysCut", days_cut );         // kept, but not whole
  about.insert( "logDaysLeftOut", days_left_out ); // past the total: not in the file at all
  about.insert( "logBytes", log_bytes );

  QList<QPair<QString, QByteArray>> list;
  list.append( { QStringLiteral( "about.json" ), jsonBytes( about ) } );
  list.append( { QStringLiteral( "network.json" ), jsonBytes( QJsonObject{ { "state", facts.state }, { "networks", facts.networks },
                                                                       { "networkStats", facts.networkStats }, { "meshStats", facts.meshStats } } ) } );
  list.append( { QStringLiteral( "peers.json" ), jsonBytes( QJsonObject{ { "peers", facts.peers } } ) } );

  if( !facts.settingsFilePath.isEmpty() && QFileInfo::exists( facts.settingsFilePath ) )
    list.append( { QStringLiteral( "settings/" ) + SettingsFilePath::fileName() + QStringLiteral( ".txt" ), SupportRedaction::cleanedSettings( facts.settingsFilePath ) } );
  if( !facts.rcFilePath.isEmpty() && QFileInfo::exists( facts.rcFilePath ) )
  {
    // As the log says it: the form, then each key with what this version made of it.
    const RcFile rc = RcFile::read( facts.rcFilePath );
    QByteArray text = QStringLiteral( "rc: %1\n" ).arg( rc.formWords() ).toUtf8();
    for( const QString& line : rc.describedLines() )
      text += line.toUtf8() + '\n';
    list.append( { QStringLiteral( "settings/beebeep.rc.txt" ), text } );
  }
  int hosts_index = 0;
  for( const QString& hosts_path : facts.hostsFilePaths )
  {
    QFile hosts( hosts_path );
    if( !hosts.open( QIODevice::ReadOnly ) )
      continue;
    // Host names, addresses and comments only: the file holds no secret, and the administrator wrote it to be read.
    ++hosts_index;
    const QString name = hosts_index == 1 ? QStringLiteral( "settings/beehosts.ini" ) : QStringLiteral( "settings/beehosts-%1.ini" ).arg( hosts_index );
    list.append( { name, QStringLiteral( "; %1\n" ).arg( QDir::toNativeSeparators( hosts_path ) ).toUtf8() + hosts.readAll() } );
  }

  // What the crash reports say, from the newest: a report holds no secret, and it goes through the same rule as every JSON here.
  const QList<CrashReportEntry> crash_reports = CrashReportStore::list( facts.dataFolder );
  for( const CrashReportEntry& report : crash_reports )
    list.append( { QStringLiteral( "crashes/" ) + report.fileName, jsonBytes( CrashReportStore::content( facts.dataFolder, report.fileName ) ) } );

  list.append( logs );
  return list;
}

QStringList SupportFile::logFilesBetween( const QString& folder, const QDate& first_day, const QDate& last_day )
{
  QStringList names;
  for( const LogDay& day : logDays( folder, first_day, last_day ) )
    names.append( QFileInfo( day.path ).fileName() );
  return names;
}

QString SupportFile::crashFileName( const QString& report_file_name )
{
  return QStringLiteral( "beebeep-" ) + QFileInfo( report_file_name ).completeBaseName() + QStringLiteral( ".zip" );
}

namespace
{

/** @brief The report and the logs of its run, cut to the file's caps. */
QList<QPair<QString, QByteArray>> crashReportAndLogs( const SupportFacts& facts, const QString& report_file_name )
{
  const QJsonObject report = CrashReportStore::content( facts.dataFolder, report_file_name );
  const QDateTime found_at = QDateTime::fromString( report.value( QLatin1String( "foundAt" ) ).toString(), Qt::ISODate );
  const QDateTime started_at = QDateTime::fromString( report.value( QLatin1String( "startedAt" ) ).toString(), Qt::ISODate );
  const QDate last_day = found_at.isValid() ? found_at.date() : facts.madeAt.date();
  const QDate first_day = ( started_at.isValid() ? started_at.date() : last_day ).addDays( -1 ); // that run and the day before
  const QList<LogDay> days = logDays( facts.logFolder, first_day, last_day );

  // The days that fit in c_maxLogBytes, told by their sizes, the newest at least; read once, each pass below only cuts them again.
  std::vector<LogDayExcerpt> excerpts;
  qint64 days_bytes = 0;
  for( const LogDay& day : days )
  {
    days_bytes += qMin( QFileInfo( day.path ).size(), SupportFile::c_maxLogFileBytes );
    if( !excerpts.empty() && days_bytes > SupportFile::c_maxLogBytes )
      break;
    excerpts.emplace_back( day.path, SupportFile::c_maxLogFileBytes );
  }

  // Each pass takes one day less, then fewer bytes of the one day left, so it ends.
  auto days_kept = static_cast<qsizetype>( excerpts.size() );
  qint64 bytes_per_day = SupportFile::c_maxLogFileBytes;
  for( ;; )
  {
    QList<QPair<QString, QByteArray>> logs;
    qint64 log_bytes = 0;
    QJsonArray days_cut;
    QJsonArray days_left_out;
    for( qsizetype i = 0; i < days.size(); ++i )
    {
      const QString day_text = days.at( i ).date.toString( Qt::ISODate );
      if( i >= days_kept )
      {
        days_left_out.append( day_text );
        continue;
      }
      const LogDayExcerpt& excerpt = excerpts.at( static_cast<size_t>( i ) );
      logs.append( { QStringLiteral( "logs/" ) + QFileInfo( days.at( i ).path ).fileName(), excerpt.text( bytes_per_day ) } );
      log_bytes += logs.constLast().second.size();
      if( excerpt.isCutAt( bytes_per_day ) )
        days_cut.append( day_text );
    }

    QJsonObject told = report;
    told.insert( "logDaysCut", days_cut );
    told.insert( "logDaysLeftOut", days_left_out );
    QList<QPair<QString, QByteArray>> entries{ { report_file_name, jsonBytes( told ) } };
    entries.append( logs );

    if( logs.isEmpty() )
      return entries;
    // Logs shrink about ten to one, so a file under its compressed cap can still hold more than ever goes in a support file.
    if( log_bytes <= SupportFile::c_maxLogBytes )
    {
      const qint64 zipped = zippedBytes( entries, facts.madeAt );
      if( zipped >= 0 && zipped <= SupportFile::c_maxCrashFileBytes )
        return entries;
    }
    if( days_kept > 1 )
      --days_kept;
    else if( bytes_per_day > c_smallestCrashLogBytes )
      bytes_per_day /= 2;
    else
      days_kept = 0;
  }
}

} // namespace

QList<QPair<QString, QByteArray>> SupportFile::crashEntries( const SupportFacts& facts, const QString& report_file_name, bool include_snapshot, bool* snapshot_left_out )
{
  QList<QPair<QString, QByteArray>> entries = crashReportAndLogs( facts, report_file_name );
  if( snapshot_left_out != nullptr )
    *snapshot_left_out = false;
  if( !include_snapshot )
    return entries;

  const QString snapshot_path = CrashSnapshot::fileOf( CrashReportStore::content( facts.dataFolder, report_file_name ) );
  if( snapshot_path.isEmpty() )
    return entries;

  // **The logs are never cut to make room**: too big as it is, the snapshot stays on this machine and the screen says so.
  const QFileInfo snapshot( snapshot_path );
  QFile file( snapshot_path );
  if( snapshot.size() <= c_maxSnapshotBytesRead && file.open( QIODevice::ReadOnly ) )
  {
    entries.append( { QStringLiteral( "snapshot/" ) + snapshot.fileName(), file.readAll() } );
    const qint64 zipped = zippedBytes( entries, facts.madeAt );
    if( zipped >= 0 && zipped <= c_maxCrashFileBytes )
      return entries;
    entries.removeLast();
  }
  if( snapshot_left_out != nullptr )
    *snapshot_left_out = true;
  return entries;
}

QString SupportFile::write( const SupportFacts& facts, QString* error_text )
{
  const auto fail = [ error_text ]( const QString& reason )
  {
    qCWarning( lcCore ) << "SupportFile:" << qPrintable( reason );
    if( error_text != nullptr )
      *error_text = reason;
    return QString();
  };

  if( facts.destinationFolder.isEmpty() || !QDir().mkpath( facts.destinationFolder ) )
    return fail( QStringLiteral( "the folder \"%1\" cannot be made" ).arg( facts.destinationFolder ) );

  const QString path = QDir( facts.destinationFolder ).absoluteFilePath( fileName( facts.madeAt ) );
  QSaveFile file( path );
  if( !file.open( QIODevice::WriteOnly ) )
    return fail( QStringLiteral( "\"%1\" cannot be opened: %2" ).arg( path, file.errorString() ) );
  if( !ZipWriter::write( file, entries( facts ), facts.madeAt ) )
  {
    file.cancelWriting();
    return fail( QStringLiteral( "\"%1\" could not be written" ).arg( path ) );
  }
  if( !file.commit() )
    return fail( QStringLiteral( "\"%1\" could not be saved: %2" ).arg( path, file.errorString() ) );

  qCDebug( lcCore ) << "SupportFile: written" << qPrintable( path ) << QFileInfo( path ).size() << "bytes";
  return path;
}

QString SupportFile::writeCrashFile( const SupportFacts& facts, const QString& report_file_name, QString* error_text, bool include_snapshot, bool* snapshot_left_out )
{
  const QString path = QDir( facts.destinationFolder ).filePath( crashFileName( report_file_name ) );
  const auto refuse = [ & ]( const QString& reason )
  {
    qCWarning( lcApp ) << "SupportFile:" << qPrintable( reason );
    if( error_text != nullptr )
      *error_text = reason;
    return QString();
  };

  if( CrashReportStore::content( facts.dataFolder, report_file_name ).isEmpty() )
    return refuse( QStringLiteral( "no crash report named %1" ).arg( report_file_name ) );
  if( !QDir().mkpath( facts.destinationFolder ) )
    return refuse( QStringLiteral( "cannot make the folder %1" ).arg( facts.destinationFolder ) );

  QSaveFile file( path );
  if( !file.open( QIODevice::WriteOnly ) )
    return refuse( QStringLiteral( "cannot write %1: %2" ).arg( path, file.errorString() ) );
  if( !ZipWriter::write( file, crashEntries( facts, report_file_name, include_snapshot, snapshot_left_out ), facts.madeAt ) )
    return refuse( QStringLiteral( "cannot make the file %1" ).arg( path ) );
  if( !file.commit() )
    return refuse( QStringLiteral( "cannot write %1: %2" ).arg( path, file.errorString() ) );
  return path;
}
