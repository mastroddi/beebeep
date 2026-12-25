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

#include "Log.h"
#include "LogText.h"
#include "BackupExclusion.h"
#include "DiskSpace.h"
#include "MainThreadBacktrace.h"
#include "PanicLogCategories.h"

#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QSettings>
#include <QStringList>
#include <QTextStream>

#include <cstdio>
#include <cstdlib>

#if defined( Q_OS_WIN )
#ifndef NOMINMAX
#define NOMINMAX // windows.h's min/max macros would break any std::min after it
#endif
#include <windows.h>

#include <io.h>
#endif

Q_LOGGING_CATEGORY( lcApp, "beebeep.app" )
Q_LOGGING_CATEGORY( lcCore, "beebeep.core" )
Q_LOGGING_CATEGORY( lcNetwork, "beebeep.network" )
Q_LOGGING_CATEGORY( lcDatabase, "beebeep.database" )
Q_LOGGING_CATEGORY( lcServiceHost, "beebeep.servicehost" )
Q_LOGGING_CATEGORY( lcUi, "beebeep.ui" )
Q_LOGGING_CATEGORY( lcPlugins, "beebeep.plugins" )

namespace
{

// A separate, higher floor than DatabaseMain's own 128MiB write tier --
// deliberately not DiskSpace::c_minimumFreeBytes, since this project no
// longer treats "enough space" as one single, shared number: the log is
// the most disposable of the two files this checks (see
// openTodaysLogFile_locked()'s own comment on why a low finding here
// simply skips today's file rather than deferring anything -- retried
// fresh at the next midnight rollover, in case space freed up by then),
// so it can afford to be the more conservative of the two.
constexpr qint64 c_logFileMinimumFreeBytes = 256LL * 1024 * 1024;

constexpr auto c_panicModeSettingsKey = "Log/PanicMode";

QFile* gp_logFile = Q_NULLPTR;
QMutex g_logMutex;

// Both only ever read/written with g_logMutex already held. g_logDir
// empty means "console-only, no file logging requested" -- the same
// meaning install()'s own log_dir parameter being empty already has.
QString g_logDir;
QDate g_currentLogDate;
QString g_runHeader; // Log::setRunHeader(): written again at the top of each file opened later
bool g_holding = false;  // Log::holdUntilInstalled() until install()
QStringList g_heldLines; // the lines said meanwhile, formatted with their own time
int g_heldDropped = 0;   // past Log::c_maxHeldLines

/**
 * @brief (Re)opens gp_logFile for date's own dated log file inside log_dir, pruning old ones -- caller must already hold g_logMutex.
 *
 * Deliberately logs nothing itself, success or failure: called both from
 * install() (before the message handler even exists yet) and from
 * messageHandler()'s own midnight-rollover check (already holding
 * g_logMutex, and already inside the message handler) -- a qCDebug/
 * qCWarning call from here would re-enter messageHandler() and deadlock
 * on the non-recursive g_logMutex it's already holding. install() re-derives
 * its own diagnosis afterward, once the lock is released, for exactly
 * this reason; the rollover path stays silent (the new file's own dated
 * name already says which day its content belongs to).
 */
QString formatMessage( QtMsgType type, const QMessageLogContext& context, const QString& message );

void openTodaysLogFile_locked( const QString& log_dir, const QDate& date )
{
  delete gp_logFile;
  gp_logFile = Q_NULLPTR;
  MainThreadBacktrace::followLogFile( -1 ); // its own descriptor, never this file's: the console until a file opens
  g_currentLogDate = date;

  if( log_dir.isEmpty() )
    return;

  const QString path = Log::dailyLogFilePath( log_dir, date );

  // Checked before ever attempting to open the file: a disk with too
  // little room left to reliably hold even today's log is treated the
  // same as "can't be opened at all" below -- console-only, never a hard
  // failure.
  if( !DiskSpace::hasEnoughFreeSpace( path, c_logFileMinimumFreeBytes ) )
    return;

  // Append, not Truncate: unlike the old one-file-per-run design, a
  // second run landing on the same calendar day (or a midnight rollover
  // finding yesterday's file still around from before this process even
  // started) both belong in the same dated file, not a fresh empty one.
  auto* file = new QFile( path );
  if( file->open( QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text ) )
  {
    gp_logFile = file;
    MainThreadBacktrace::followLogFile( file->handle() );
    BackupExclusion::excludeFromBackup( path ); // a log is not data a restored phone needs (iOS; nothing elsewhere)
  }
  else
    delete file;

  if( gp_logFile && !g_runHeader.isEmpty() )
  {
    const QMessageLogContext context( nullptr, 0, nullptr, lcApp().categoryName() );
    QTextStream stream( gp_logFile );
    stream << formatMessage( QtInfoMsg, context, g_runHeader ) << Qt::endl;
  }

  Log::pruneOldLogFiles( log_dir );
}

const char* levelLabel( QtMsgType type )
{
  switch( type )
  {
  case QtDebugMsg:    return "DEBUG";
  case QtInfoMsg:     return "INFO ";
  case QtWarningMsg:  return "WARN ";
  case QtCriticalMsg: return "ERROR";
  case QtFatalMsg:     return "FATAL";
  }
  return "?????";
}

QString formatMessage( QtMsgType type, const QMessageLogContext& context, const QString& message )
{
  const QString timestamp = QDateTime::currentDateTime().toString( QStringLiteral( "HH:mm:ss.zzz" ) );

  // **Every line names its category, Qt's "default" too**: a message without
  // one would begin where the category stands, and a text that opens like a
  // category would be taken for a line of it by whoever sorts the log
  // (LogDayExcerpt).
  const QString category = context.category ? QString::fromUtf8( context.category ) : QStringLiteral( "default" );

  // **One message, one line, whatever it holds**: a peer's name printed
  // raw (qPrintable()) with a line break in it would otherwise write a
  // line of its own that reads like any other, and a terminal's escape
  // sequence would reach whoever follows the log live. A message's own
  // line breaks show as "\n" -- Qt's multi-line warnings too.
  // The home folder is written <home> in every message (LogText::homeHidden()):
  // the account's name is a person's name, whatever line forgot ownPath().
  // An address that carries a person's data is cut (LogText::addressesHidden()):
  // Qt itself writes the one of a picture it cannot draw.
  const QString one_line = LogText::addressesHidden( LogText::homeHidden( LogText::escaped( message ) ) );
  return QStringLiteral( "%1 [%2] %3: %4" ).arg( timestamp, QLatin1String( levelLabel( type ) ), category, one_line );
}

/**
 * @brief Writes line and a newline to console (stdout or stderr) as whoever reads that stream reads text.
 *
 * **On Windows, wide text to a real console** (WriteConsoleW): a console
 * shows its own code page (cp850 on a Western Windows), where the UTF-8
 * bytes of an accented letter would show as two other characters. Anywhere else --
 * a file, a pipe, a parent process, every other system -- the UTF-8 bytes,
 * as the log file holds them. Flushed every line: stdout and stderr are
 * fully buffered whenever they are not a terminal, which would delay or
 * lose exactly the lines someone follows live.
 */
void writeConsoleLine( FILE* console, const QString& line )
{
#if defined( Q_OS_WIN )
  const auto handle = reinterpret_cast<HANDLE>( _get_osfhandle( _fileno( console ) ) );
  DWORD mode = 0;
  if( handle != INVALID_HANDLE_VALUE && GetConsoleMode( handle, &mode ) )
  {
    std::fflush( console ); // what the C runtime still holds goes first
    const QString text = line + QLatin1Char( '\n' );
    DWORD written = 0;
    WriteConsoleW( handle, reinterpret_cast<const wchar_t*>( text.utf16() ), static_cast<DWORD>( text.size() ), &written, nullptr );
    return;
  }
#endif
  const QByteArray bytes = line.toUtf8();
  std::fwrite( bytes.constData(), 1, static_cast<size_t>( bytes.size() ), console );
  std::fputc( '\n', console );
  std::fflush( console );
}

void messageHandler( QtMsgType type, const QMessageLogContext& context, const QString& message )
{
  const QString formatted = formatMessage( type, context, message );

  writeConsoleLine( type >= QtWarningMsg ? stderr : stdout, formatted );

  QMutexLocker locker( &g_logMutex );

  // Cheap on every single line (one QDate compare) rather than a timer of
  // its own -- see this namespace's own class comment on why a long
  // session needs this at all, not just at install() time.
  if( !g_logDir.isEmpty() && QDate::currentDate() != g_currentLogDate )
    openTodaysLogFile_locked( g_logDir, QDate::currentDate() );

  if( gp_logFile )
  {
    QTextStream stream( gp_logFile );
    stream << formatted << Qt::endl;
    stream.flush();
  }
  locker.unlock();

  if( type == QtFatalMsg )
    std::abort();
}

void holdingHandler( QtMsgType type, const QMessageLogContext& context, const QString& message )
{
  const QString formatted = formatMessage( type, context, message );

  writeConsoleLine( type >= QtWarningMsg ? stderr : stdout, formatted );

  {
    QMutexLocker locker( &g_logMutex );
    if( g_heldLines.size() < Log::c_maxHeldLines )
      g_heldLines.append( formatted );
    else
      ++g_heldDropped;
  }

  if( type == QtFatalMsg )
    std::abort();
}

/** @brief Writes the held lines into gp_logFile, after the run header its opening wrote, and stops holding -- caller holds g_logMutex. */
void writeHeldLines_locked()
{
  if( gp_logFile )
  {
    QTextStream stream( gp_logFile );
    for( const QString& line : std::as_const( g_heldLines ) )
      stream << line << Qt::endl;
    if( g_heldDropped > 0 )
    {
      const QMessageLogContext context( nullptr, 0, nullptr, lcApp().categoryName() );
      stream << formatMessage( QtWarningMsg, context, QStringLiteral( "%1 more line(s) said before the log opened were not kept" ).arg( g_heldDropped ) )
             << Qt::endl;
    }
    stream.flush();
  }
  g_heldLines.clear();
  g_heldDropped = 0;
  g_holding = false;
}

} // anonymous namespace

namespace Log
{

QString dailyLogFilePath( const QString& log_dir, const QDate& date )
{
  return log_dir + QStringLiteral( "/beebeep-" ) + date.toString( QStringLiteral( "yyyy-MM-dd" ) ) + QStringLiteral( ".log" );
}

int pruneOldLogFiles( const QString& log_dir, const QDateTime& now )
{
  const QDir dir( log_dir );
  if( !dir.exists() )
    return 0;

  const QDateTime cutoff = now.addDays( -c_logRetentionDays );
  int removed_count = 0;

  const QFileInfoList entries = dir.entryInfoList( { QStringLiteral( "beebeep-*.log" ) }, QDir::Files );
  for( const QFileInfo& entry : entries )
  {
    if( entry.lastModified() < cutoff && QFile::remove( entry.absoluteFilePath() ) )
      ++removed_count;
  }

  return removed_count;
}

void install( const QString& log_dir )
{
  {
    QMutexLocker locker( &g_logMutex );
    g_logDir = log_dir;
    openTodaysLogFile_locked( log_dir, QDate::currentDate() );
    if( g_holding )
      writeHeldLines_locked();
  }

  qInstallMessageHandler( messageHandler );

  if( gp_logFile )
  {
    qCDebug( lcApp ) << "Logging this run to" << qPrintable( LogText::ownPath( gp_logFile->fileName() ) );
  }
  else if( !log_dir.isEmpty() )
  {
    // Re-derives the same diagnosis openTodaysLogFile_locked() already
    // acted on, now that it's safe to actually log about it (outside
    // g_logMutex, with the handler already installed) -- see that
    // function's own comment on why it can't log this itself.
    const QString path = dailyLogFilePath( log_dir, QDate::currentDate() );
    if( !DiskSpace::hasEnoughFreeSpace( path, c_logFileMinimumFreeBytes ) )
      qCWarning( lcApp ) << "Skipping log file -- low disk space (" << ( DiskSpace::availableBytes( path ) / ( 1024 * 1024 ) )
                          << "MiB free) at" << qPrintable( LogText::ownPath( QFileInfo( path ).absolutePath() ) ) << "-- console output only";
    else
      qCWarning( lcApp ) << "Unable to open log file" << qPrintable( LogText::ownPath( path ) ) << "-- console output only";
  }
#if defined( Q_OS_WIN )
  // The manifest's activeCodePage at work, or not: a Windows older than 10 1903 ignores it.
  const UINT code_page = GetACP();
  qCDebug( lcApp ) << "Windows' active code page is" << code_page
                   << ( code_page == CP_UTF8 ? "(UTF-8)" : "(not UTF-8: what it cannot hold is lost in the log and on the command line)" );
#endif
}

void setRunHeader( const QString& line )
{
  bool holding = false;
  {
    QMutexLocker locker( &g_logMutex );
    g_runHeader = line;
    holding = g_holding;
  }
  if( line.isEmpty() )
    return;
  if( holding )
  {
    // The file install() opens starts with it: kept, it would come twice.
    const QMessageLogContext context( nullptr, 0, nullptr, lcApp().categoryName() );
    writeConsoleLine( stdout, formatMessage( QtInfoMsg, context, line ) );
    return;
  }
  qCInfo( lcApp ).noquote() << line;
}

void holdUntilInstalled()
{
  {
    QMutexLocker locker( &g_logMutex );
    g_holding = true;
    g_heldLines.clear();
    g_heldDropped = 0;
  }
  qInstallMessageHandler( holdingHandler );
}

void enablePanicMode()
{
  qCWarning( lcApp ) << "Panic mode enabled: BeeBEEP's logging categories, and those of Qt that never hold what a person writes, are now verbose";
  QLoggingCategory::setFilterRules( PanicLogCategories::filterRules() );
}

bool isPanicModeEnabled( QSettings& settings )
{
  return settings.value( QLatin1String( c_panicModeSettingsKey ), false ).toBool();
}

void setPanicModeEnabled( QSettings& settings, bool enabled )
{
  settings.setValue( QLatin1String( c_panicModeSettingsKey ), enabled );
}

} // namespace Log
