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

#include "InstallationPackage.h"

#include <QCoreApplication>
#include <QDir>

namespace
{
constexpr auto c_debianFolder = "/usr/lib/beebeep";
constexpr auto c_playStorePackage = "com.android.vending";
constexpr auto c_packageInstallerSuffix = ".packageinstaller";

/** @brief folder with '/' separators and no trailing one -- by hand: fromNativeSeparators() is a no-op where the tests run. */
QString windowsFolder( QString folder )
{
  return QDir::cleanPath( folder.replace( QLatin1Char( '\\' ), QLatin1Char( '/' ) ) );
}

/** @brief Two Windows folders the same, whatever their separators, trailing separator or case. */
bool sameWindowsFolder( const QString& first, const QString& second )
{
  if( first.isEmpty() || second.isEmpty() )
    return false;
  return windowsFolder( first ).compare( windowsFolder( second ), Qt::CaseInsensitive ) == 0;
}
}

namespace InstallationPackage
{

QString fromWindows( const QString& executable_folder, const QString& setup_folder, const QString& msi_folder, bool under_program_files )
{
  if( sameWindowsFolder( executable_folder, msi_folder ) )
    return QStringLiteral( "msi" );
  if( sameWindowsFolder( executable_folder, setup_folder ) )
    return QStringLiteral( "setup" );
  // An installer's folder whose mark is gone or names elsewhere: not a zip anybody unpacked there.
  return under_program_files ? QStringLiteral( "other" ) : QStringLiteral( "portable" );
}

QString fromLinux( const QString& appimage_variable, const QString& executable_folder )
{
  if( !appimage_variable.isEmpty() )
    return QStringLiteral( "appimage" );
  if( QDir::cleanPath( executable_folder ) == QLatin1String( c_debianFolder ) )
    return QStringLiteral( "deb" );
  return QStringLiteral( "tar" );
}

QString fromAndroidInstaller( const QString& installer_package )
{
  if( installer_package == QLatin1String( c_playStorePackage ) )
    return QStringLiteral( "store" );
  if( installer_package.isEmpty() || installer_package.endsWith( QLatin1String( c_packageInstallerSuffix ) ) )
    return QStringLiteral( "apk" );
  return QStringLiteral( "other" ); // another store: never counted as either
}

#if !defined( Q_OS_WIN ) && !defined( Q_OS_ANDROID )
QString detect()
{
#if defined( Q_OS_IOS )
  return QStringLiteral( "store" );
#elif defined( Q_OS_MACOS )
  return QStringLiteral( "dmg" );
#elif defined( Q_OS_LINUX )
  return fromLinux( qEnvironmentVariable( "APPIMAGE" ), QCoreApplication::applicationDirPath() );
#else
  return QStringLiteral( "other" );
#endif
}
#endif

} // namespace InstallationPackage
