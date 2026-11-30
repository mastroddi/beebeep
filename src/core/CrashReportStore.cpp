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

#include "CrashReportStore.h"
#include "CrashSnapshot.h"
#include "Log.h"
#include "LogText.h"
#include "SupportFile.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSysInfo>

#include <algorithm>

namespace
{
constexpr auto c_zipPathKey = "zipPath";
constexpr auto c_zipHoldsSnapshotKey = "zipHoldsSnapshot"; // the zip carries the memory snapshot: kept no longer than it
constexpr auto c_timeFormat = "yyyyMMdd-HHmmss";
const QString c_reportNamePattern = QStringLiteral( "^crash-(\\d{8}-\\d{6})\\.json$" );

bool writeJson( const QString& path, const QJsonObject& object )
{
  QSaveFile file( path );
  if( file.open( QIODevice::WriteOnly ) && file.write( QJsonDocument( object ).toJson( QJsonDocument::Indented ) ) >= 0 && file.commit() )
    return true;
  qCWarning( lcApp ) << "CrashReportStore cannot write" << qPrintable( LogText::ownPath( path ) ) << "--" << qPrintable( file.errorString() );
  return false;
}

QJsonObject readJson( const QString& path )
{
  QFile file( path );
  if( !file.open( QIODevice::ReadOnly ) )
    return QJsonObject();
  return QJsonDocument::fromJson( file.readAll() ).object();
}

// A bare report name of ours, or empty: what comes from a screen never walks out of the folder.
QString checkedPath( const QString& data_folder, const QString& report_file_name )
{
  if( data_folder.isEmpty() || !QRegularExpression( c_reportNamePattern ).match( report_file_name ).hasMatch() )
    return QString();
  return QDir( CrashReportStore::folder( data_folder ) ).filePath( report_file_name );
}

// The zip recorded in a report, only when it is still the file Send made: same name, where it was written.
QString recordedZip( const QJsonObject& report, const QString& report_file_name )
{
  const QString zip_path = report.value( QLatin1String( c_zipPathKey ) ).toString();
  if( zip_path.isEmpty() || QFileInfo( zip_path ).fileName() != SupportFile::crashFileName( report_file_name ) || !QFile::exists( zip_path ) )
    return QString();
  return zip_path;
}
}

bool CrashReportStore::asksNotice( const QString& kind )
{
  return kind == QLatin1String( c_kindDidNotEnd );
}

QString CrashReportStore::folder( const QString& data_folder )
{
  return QDir( data_folder ).filePath( QStringLiteral( "crashes" ) );
}

QString CrashReportStore::write( const QString& data_folder, const RunMarkerFacts& marker, const QDateTime& found_at, const QJsonObject& platform_facts )
{
  const QString crashes = folder( data_folder );
  if( !QDir().mkpath( crashes ) )
  {
    qCWarning( lcApp ) << "CrashReportStore cannot make" << qPrintable( crashes );
    return QString();
  }

  const QDate first_day = marker.startedAt.isValid() ? marker.startedAt.date() : found_at.date();
  const QJsonObject report{
    { "kind", QLatin1String( marker.teardownOverran ? c_kindTeardownOverran : c_kindDidNotEnd ) },
    { "markerReadable", marker.readable },
    { "version", marker.version },
    { "commit", marker.commit },
    { "startedAt", marker.startedAt.isValid() ? marker.startedAt.toString( Qt::ISODateWithMs ) : QString() },
    { "foundAt", found_at.toString( Qt::ISODateWithMs ) },
    { "system", QJsonObject{ { "product", QSysInfo::prettyProductName() }, { "kernel", QSysInfo::kernelVersion() }, { "cpu", QSysInfo::currentCpuArchitecture() },
                             { "qt", QString::fromLatin1( qVersion() ) } } },
    { "logFiles", QJsonArray::fromStringList( SupportFile::logFilesBetween( data_folder, first_day, found_at.date() ) ) },
    { "platformFacts", platform_facts }
  };

  const QString file_name = QStringLiteral( "crash-%1.json" ).arg( found_at.toString( QLatin1String( c_timeFormat ) ) );
  if( !writeJson( QDir( crashes ).filePath( file_name ), report ) )
    return QString();

  const QList<CrashReportEntry> reports = list( data_folder );
  for( qsizetype i = c_maxReports; i < reports.size(); ++i )
    (void)remove( data_folder, reports.at( i ).fileName );
  return file_name;
}

QList<CrashReportEntry> CrashReportStore::list( const QString& data_folder )
{
  QList<CrashReportEntry> reports;
  if( data_folder.isEmpty() )
    return reports;

  const QRegularExpression pattern( c_reportNamePattern );
  const QFileInfoList files = QDir( folder( data_folder ) ).entryInfoList( { QStringLiteral( "crash-*.json" ) }, QDir::Files );
  for( const QFileInfo& file : files )
  {
    const QRegularExpressionMatch match = pattern.match( file.fileName() );
    if( !match.hasMatch() )
      continue;
    const QJsonObject report = readJson( file.absoluteFilePath() );
    CrashReportEntry entry;
    entry.fileName = file.fileName();
    entry.path = file.absoluteFilePath();
    entry.madeAt = QDateTime::fromString( match.captured( 1 ), QLatin1String( c_timeFormat ) );
    entry.version = report.value( QLatin1String( "version" ) ).toString();
    entry.kind = report.value( QLatin1String( "kind" ) ).toString();
    entry.sizeBytes = file.size();
    entry.zipPath = recordedZip( report, entry.fileName );
    entry.zipBytes = entry.zipPath.isEmpty() ? 0 : QFileInfo( entry.zipPath ).size();
    entry.hasSnapshot = !CrashSnapshot::fileOf( report ).isEmpty();
    reports.append( entry );
  }
  std::sort( reports.begin(), reports.end(), []( const CrashReportEntry& a, const CrashReportEntry& b ) { return a.madeAt > b.madeAt; } );
  return reports;
}

QJsonObject CrashReportStore::content( const QString& data_folder, const QString& report_file_name )
{
  const QString path = checkedPath( data_folder, report_file_name );
  if( path.isEmpty() )
    return QJsonObject();
  QJsonObject report = readJson( path );
  report.remove( QLatin1String( c_zipPathKey ) );
  return report;
}

bool CrashReportStore::recordZip( const QString& data_folder, const QString& report_file_name, const QString& zip_path, bool snapshot_included )
{
  const QString path = checkedPath( data_folder, report_file_name );
  if( path.isEmpty() || !QFile::exists( path ) )
    return false;
  QJsonObject report = readJson( path );
  const QString snapshot_path = snapshot_included ? CrashSnapshot::fileOf( report ) : QString();
  report.insert( QLatin1String( c_zipPathKey ), zip_path );
  if( snapshot_path.isEmpty() )
    report.remove( QLatin1String( c_zipHoldsSnapshotKey ) );
  else
    report.insert( QLatin1String( c_zipHoldsSnapshotKey ), true );
  if( !writeJson( path, report ) )
    return false;
  if( !snapshot_path.isEmpty() && !QFile::remove( snapshot_path ) )
    qCWarning( lcApp ) << "CrashReportStore cannot remove" << qPrintable( LogText::ownPath( snapshot_path ) );
  return true;
}

int CrashReportStore::sweepSnapshotZips( const QString& data_folder, const QDateTime& now )
{
  const QDateTime oldest_kept = now.addDays( -CrashSnapshot::c_keptDays );
  int removed = 0;
  for( const CrashReportEntry& entry : list( data_folder ) )
  {
    QJsonObject report = readJson( entry.path );
    if( !report.value( QLatin1String( c_zipHoldsSnapshotKey ) ).toBool() || entry.zipPath.isEmpty() || QFileInfo( entry.zipPath ).lastModified() >= oldest_kept )
      continue;
    if( !QFile::remove( entry.zipPath ) )
    {
      qCWarning( lcApp ) << "CrashReportStore cannot remove" << qPrintable( LogText::ownPath( entry.zipPath ) );
      continue;
    }
    report.remove( QLatin1String( c_zipPathKey ) );
    report.remove( QLatin1String( c_zipHoldsSnapshotKey ) );
    (void)writeJson( entry.path, report );
    ++removed;
  }
  if( removed > 0 )
    qCInfo( lcApp ) << "CrashReportStore removed" << removed << "crash file(s) holding a memory snapshot, older than" << CrashSnapshot::c_keptDays << "days";
  return removed;
}

bool CrashReportStore::remove( const QString& data_folder, const QString& report_file_name )
{
  const QString path = checkedPath( data_folder, report_file_name );
  if( path.isEmpty() )
    return false;
  const QJsonObject report = readJson( path );
  const QString zip_path = recordedZip( report, report_file_name );
  if( !zip_path.isEmpty() && !QFile::remove( zip_path ) )
    qCWarning( lcApp ) << "CrashReportStore cannot remove" << qPrintable( LogText::ownPath( zip_path ) );
  const QString snapshot_path = CrashSnapshot::fileOf( report );
  if( !snapshot_path.isEmpty() && !QFile::remove( snapshot_path ) )
    qCWarning( lcApp ) << "CrashReportStore cannot remove" << qPrintable( LogText::ownPath( snapshot_path ) );
  if( !QFile::remove( path ) )
  {
    qCWarning( lcApp ) << "CrashReportStore cannot remove" << qPrintable( LogText::ownPath( path ) );
    return false;
  }
  return true;
}
