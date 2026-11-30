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

#include "SignInFolders.h"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

namespace
{

/** @brief path made absolute and clean, then resolved through its nearest existing ancestor (links followed there); the rest appended as written. */
QString resolved( const QString& path )
{
  QString rest;
  QString existing = QDir::cleanPath( QFileInfo( path ).absoluteFilePath() );
  while( !existing.isEmpty() && !QFileInfo::exists( existing ) )
  {
    const QFileInfo info( existing );
    const QString parent = info.path();
    if( parent == existing )
      break; // a root that does not exist: nothing to resolve
    rest = rest.isEmpty() ? info.fileName() : info.fileName() + QLatin1Char( '/' ) + rest;
    existing = parent;
  }
  QString base = QFileInfo( existing ).canonicalFilePath();
  if( base.isEmpty() )
    base = existing;
  if( rest.isEmpty() )
    return base;
  return QDir::cleanPath( base + QLatin1Char( '/' ) + rest );
}

/** @brief Whether path is ancestor or below it, on this system's case rule. */
bool isAtOrUnder( const QString& path, const QString& ancestor )
{
#if defined( Q_OS_WIN ) || defined( Q_OS_MACOS )
  constexpr Qt::CaseSensitivity c_case = Qt::CaseInsensitive;
#else
  constexpr Qt::CaseSensitivity c_case = Qt::CaseSensitive;
#endif
  if( ancestor.isEmpty() )
    return false;
  if( path.compare( ancestor, c_case ) == 0 )
    return true;
  const QString prefix = ancestor.endsWith( QLatin1Char( '/' ) ) ? ancestor : ancestor + QLatin1Char( '/' );
  return path.startsWith( prefix, c_case );
}

} // namespace

QStringList SignInFolders::forThisSystem()
{
  QStringList folders;
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
  // An app's own folders hold nothing the system runs.
#elif defined( Q_OS_WIN )
  // ApplicationsLocation is the user's "Start Menu/Programs".
  const QString start_menu_programs = QStandardPaths::writableLocation( QStandardPaths::ApplicationsLocation );
  if( !start_menu_programs.isEmpty() )
    folders.append( start_menu_programs + QStringLiteral( "/Startup" ) );
  const QString program_data = qEnvironmentVariable( "ProgramData", QStringLiteral( "C:/ProgramData" ) );
  folders.append( QDir::fromNativeSeparators( program_data ) + QStringLiteral( "/Microsoft/Windows/Start Menu/Programs/Startup" ) );
#elif defined( Q_OS_MACOS )
  const QString home = QDir::homePath();
  folders << home + QStringLiteral( "/Library/LaunchAgents" ) << home + QStringLiteral( "/Library/LaunchDaemons" )
          << QStringLiteral( "/Library/LaunchAgents" ) << QStringLiteral( "/Library/LaunchDaemons" );
#else
  const QString config_home = qEnvironmentVariable( "XDG_CONFIG_HOME" );
  folders.append( ( config_home.isEmpty() ? QDir::homePath() + QStringLiteral( "/.config" ) : config_home ) + QStringLiteral( "/autostart" ) );
  QString config_dirs = qEnvironmentVariable( "XDG_CONFIG_DIRS" );
  if( config_dirs.isEmpty() )
    config_dirs = QStringLiteral( "/etc/xdg" );
  for( const QString& config_dir : config_dirs.split( QLatin1Char( ':' ), Qt::SkipEmptyParts ) )
    folders.append( config_dir + QStringLiteral( "/autostart" ) );
#endif
  return folders;
}

bool SignInFolders::contains( const QString& folder, const QStringList& sign_in_folders )
{
  if( folder.trimmed().isEmpty() )
    return false;
  const QString candidate = resolved( folder.trimmed() );
  for( const QString& sign_in_folder : sign_in_folders )
  {
    if( !sign_in_folder.isEmpty() && isAtOrUnder( candidate, resolved( sign_in_folder ) ) )
      return true;
  }
  return false;
}
