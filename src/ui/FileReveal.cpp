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

#include "FileReveal.h"
#include "Log.h"
#include "LogText.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QUrl>

#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#endif

namespace
{

#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
/** How long the file manager has to answer before the folder alone opens: a file manager D-Bus has to start first can take longer. */
constexpr int c_fileManagerAnswerMsecs = 2000;
#endif

bool openFolderOf( const QString& path )
{
  if( QDesktopServices::openUrl( QUrl::fromLocalFile( QFileInfo( path ).absolutePath() ) ) )
    return true;
  qCWarning( lcUi ) << "FileReveal could not open the folder of" << qPrintable( LogText::path( path ) );
  return false;
}

}

bool FileReveal::show( const QString& path )
{
#if defined( Q_OS_MACOS )
  if( QProcess::startDetached( QStringLiteral( "/usr/bin/open" ), { QStringLiteral( "-R" ), path } ) )
    return true;
#elif defined( Q_OS_WIN )
  // explorer's own quoting: the argument is one word with the path inside it, which QProcess would quote again.
  QProcess explorer;
  explorer.setProgram( QStringLiteral( "explorer.exe" ) );
  explorer.setNativeArguments( QStringLiteral( "/select,\"%1\"" ).arg( QDir::toNativeSeparators( path ) ) );
  if( explorer.startDetached() )
    return true;
#elif defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
  // The file managers' common interface; a desktop with none answers with an error, and the folder alone opens.
  // **Deliberately asynchronous**: a file manager D-Bus must start first held
  // the GUI thread for the whole timeout. The answer arrives later, so the
  // folder opens then, on an error or once c_fileManagerAnswerMsecs has passed.
  QDBusConnection bus = QDBusConnection::sessionBus();
  if( bus.isConnected() && QCoreApplication::instance() != Q_NULLPTR )
  {
    QDBusMessage call = QDBusMessage::createMethodCall( QStringLiteral( "org.freedesktop.FileManager1" ), QStringLiteral( "/org/freedesktop/FileManager1" ),
                                                        QStringLiteral( "org.freedesktop.FileManager1" ), QStringLiteral( "ShowItems" ) );
    call << QStringList{ QUrl::fromLocalFile( path ).toString( QUrl::FullyEncoded ) } << QString();
    auto* watcher = new QDBusPendingCallWatcher( bus.asyncCall( call, c_fileManagerAnswerMsecs ), QCoreApplication::instance() );
    QObject::connect( watcher, &QDBusPendingCallWatcher::finished, watcher, [path]( QDBusPendingCallWatcher* answered )
    {
      if( answered->isError() )
      {
        qCDebug( lcUi ) << "FileReveal no file manager showed" << qPrintable( LogText::path( path ) ) << "--" << qPrintable( answered->error().name() ) << "; opening its folder";
        (void)openFolderOf( path );
      }
      answered->deleteLater();
    } );
    return true;
  }
#endif
  return openFolderOf( path );
}
