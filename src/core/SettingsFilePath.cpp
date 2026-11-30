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

#include "SettingsFilePath.h"
#include "Log.h"
#include "LogText.h"
#include "PortableMode.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

namespace SettingsFilePath
{

QString fileName()
{
  return QStringLiteral( "beebeep6.ini" );
}

QString resolve( const QString& data_folder, const QString& file_name )
{
  if( file_name.isEmpty() )
    return QString();

  if( QFileInfo( file_name ).isAbsolute() )
    return file_name;

  if( !data_folder.isEmpty() )
    return QDir( data_folder ).filePath( file_name );

  const QString portable_data_folder = PortableMode::detect();
  if( !portable_data_folder.isEmpty() )
    return QDir( portable_data_folder ).filePath( file_name );

  const QString config_dir_path = defaultFolder();
  QDir config_dir( config_dir_path );
  if( !config_dir.exists() && !config_dir.mkpath( QStringLiteral( "." ) ) )
  {
    qCWarning( lcApp ) << "SettingsFilePath: cannot create the settings folder" << qPrintable( LogText::ownPath( config_dir_path ) );
    return QString();
  }

  return config_dir.filePath( file_name );
}

QString defaultFolder()
{
#if defined( Q_OS_APPLE )
  return QStandardPaths::writableLocation( QStandardPaths::GenericDataLocation ) + QLatin1Char( '/' )
         + appleFolderName( QCoreApplication::applicationName() );
#else
  return QStandardPaths::writableLocation( QStandardPaths::AppConfigLocation );
#endif
}

QString previousDefaultFolder()
{
  return QStandardPaths::writableLocation( QStandardPaths::AppConfigLocation );
}

QString appleFolderName( const QString& application_name )
{
  return QStringLiteral( "net.beebeep." ) + application_name.toLower();
}

std::unique_ptr<QSettings> open( const QString& file_path )
{
  return file_path.isEmpty() ? std::make_unique<QSettings>() : std::make_unique<QSettings>( file_path, QSettings::IniFormat );
}

} // namespace SettingsFilePath
