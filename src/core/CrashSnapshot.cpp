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

#include "CrashSnapshot.h"
#include "Log.h"
#include "LogText.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

namespace
{
constexpr auto c_folderUnderLocalAppData = "BeeBEEP/CrashDumps"; // the DumpFolder both installers give Windows, under %LOCALAPPDATA%
constexpr auto c_snapshotNameFilter = "beebeep.exe.*.dmp"; // as Windows names them: <program>.<processId>.dmp
const QRegularExpression c_bareProgramName( QStringLiteral( "^[A-Za-z0-9._-]+$" ) ); // a name read from a file never walks out of the folder
} // namespace

QString CrashSnapshot::folder()
{
  const QString local_app_data = qEnvironmentVariable( "LOCALAPPDATA" );
  if( local_app_data.isEmpty() )
    return QString();
  return QDir( QDir::fromNativeSeparators( local_app_data ) ).filePath( QLatin1String( c_folderUnderLocalAppData ) );
}

QString CrashSnapshot::fileOf( const QJsonObject& report )
{
  const QJsonObject facts = report.value( QLatin1String( "platformFacts" ) ).toObject();
  const QString program = facts.value( QLatin1String( "program" ) ).toString();
  const qint64 process_id = facts.value( QLatin1String( "processId" ) ).toInteger();
  const QString dumps = folder();
  if( dumps.isEmpty() || process_id <= 0 || !c_bareProgramName.match( program ).hasMatch() )
    return QString();

  const QFileInfo file( QDir( dumps ).filePath( QStringLiteral( "%1.%2.dmp" ).arg( program ).arg( process_id ) ) );
  const QDateTime started_at = QDateTime::fromString( report.value( QLatin1String( "startedAt" ) ).toString(), Qt::ISODateWithMs );
  if( !file.isFile() || ( started_at.isValid() && file.lastModified() < started_at ) )
    return QString();
  return file.absoluteFilePath();
}

int CrashSnapshot::sweep( const QString& snapshot_folder, const QDateTime& now )
{
  if( snapshot_folder.isEmpty() )
    return 0;
  const QDateTime oldest_kept = now.addDays( -c_keptDays );
  int removed = 0;
  const QFileInfoList files = QDir( snapshot_folder ).entryInfoList( { QLatin1String( c_snapshotNameFilter ) }, QDir::Files );
  for( const QFileInfo& file : files )
  {
    if( file.lastModified() >= oldest_kept )
      continue;
    if( QFile::remove( file.absoluteFilePath() ) )
      ++removed;
    else
      qCWarning( lcApp ) << "CrashSnapshot cannot remove" << qPrintable( LogText::ownPath( file.absoluteFilePath() ) );
  }
  if( removed > 0 )
    qCInfo( lcApp ) << "CrashSnapshot removed" << removed << "memory snapshot(s) older than" << c_keptDays << "days from" << qPrintable( LogText::ownPath( snapshot_folder ) );
  return removed;
}
