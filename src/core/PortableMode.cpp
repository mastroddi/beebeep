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

#include "PortableMode.h"
#include "FolderAccess.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

#include <algorithm>

namespace
{

/** One spelling for a folder, its name closed by a slash: "C:/Program Files/" is no beginning of "C:/Program FilesX/". */
QString comparable( const QString& folder )
{
  // Not QDir::fromNativeSeparators(), which leaves a backslash alone everywhere but on Windows: the rule is one, and tested everywhere.
  const QString path = QDir::cleanPath( QString( folder ).replace( QLatin1Char( '\\' ), QLatin1Char( '/' ) ) );
  return path.isEmpty() || path.endsWith( QLatin1Char( '/' ) ) ? path : path + QLatin1Char( '/' );
}

} // anonymous namespace

namespace PortableMode
{

bool isUnderAnyOf( const QString& folder, const QStringList& parent_folders )
{
  const QString path = comparable( folder );
  return std::any_of( parent_folders.cbegin(), parent_folders.cend(), [ &path ]( const QString& parent_folder )
  {
    return !parent_folder.isEmpty() && path.startsWith( comparable( parent_folder ), Qt::CaseInsensitive );
  } );
}

QString dataFolderFor( const QString& executable_folder, const QString& application_name, const QStringList& installation_folders )
{
  if( executable_folder.isEmpty() )
    return QString();

  // Named after the application, so two executables sharing one folder --
  // `beebeep` and `beebeep-relay` next to each other on a stick, or in a
  // build directory -- get one data folder each instead of fighting over
  // the same database (SingleInstanceGuard keys on this very path). The GUI
  // keeps the "beebeep-data" name it always had, so nothing existing moves.
  const QString name = application_name.toLower();
  const QString data_folder_name = name.isEmpty() ? QStringLiteral( "beebeep-data" ) : name + QStringLiteral( "-data" );
  const QString data_folder = QDir( executable_folder ).filePath( data_folder_name );

  if( isUnderAnyOf( executable_folder, installation_folders ) && !QFileInfo::exists( QDir( data_folder ).filePath( QStringLiteral( "beebeep.db" ) ) ) )
    return QString();
  if( !FolderAccess::isWritable( executable_folder ) )
    return QString();

  return QDir().mkpath( data_folder ) ? data_folder : QString();
}

QString detect()
{
#if defined( Q_OS_MACOS ) || defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
  return QString();
#else
  QStringList installation_folders;
#if defined( Q_OS_WIN )
  for( const char* variable : { "ProgramFiles", "ProgramFiles(x86)", "ProgramW6432" } )
    installation_folders << qEnvironmentVariable( variable );
#endif
  return dataFolderFor( QCoreApplication::applicationDirPath(), QCoreApplication::applicationName(), installation_folders );
#endif
}

} // namespace PortableMode
