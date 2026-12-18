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
#include "WindowsRegistryKey.h"

#include <QCoreApplication>
#include <QDir>

#include <windows.h>
#include <msi.h>

namespace
{
// The setup's AppId and the MSI's UpgradeCode: both never change (beebeep.iss, beebeep.wxs).
constexpr auto c_setupUninstallKey = "HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\{C2E4FCBF-62C5-43D0-8723-BF01A4E0F8C5}_is1";
constexpr wchar_t c_msiUpgradeCode[] = L"{00AAC306-D1C0-44E3-9F5B-9606B08ACF67}";
const char* const c_programFilesEnvVars[] = { "ProgramFiles", "ProgramFiles(x86)", "ProgramW6432" };

/** @brief The setup's uninstall entry's InstallLocation (the 64-bit view, where the setup writes), empty for none. */
QString setupFolder()
{
  return WindowsRegistryKey::valueOf( QString::fromLatin1( c_setupUninstallKey ), QStringLiteral( "InstallLocation" ), QSettings::Registry64Format ).toString();
}

/** @brief Where Windows Installer says BeeBEEP's MSI is installed (its ARPINSTALLLOCATION), empty for none. */
QString msiFolder()
{
  wchar_t product_code[ 39 ] = {};
  if( MsiEnumRelatedProductsW( c_msiUpgradeCode, 0, 0, product_code ) != ERROR_SUCCESS )
    return QString();
  wchar_t location[ MAX_PATH + 1 ] = {};
  DWORD size = MAX_PATH + 1;
  if( MsiGetProductInfoW( product_code, INSTALLPROPERTY_INSTALLLOCATION, location, &size ) != ERROR_SUCCESS )
    return QString();
  return QString::fromWCharArray( location, int( size ) );
}

/** @brief Whether folder is under one of the Program Files folders. */
bool isUnderProgramFiles( const QString& folder )
{
  const QString clean = QDir::cleanPath( QDir::fromNativeSeparators( folder ) ) + QLatin1Char( '/' );
  for( const char* variable : c_programFilesEnvVars )
  {
    const QString root = qEnvironmentVariable( variable );
    if( !root.isEmpty() && clean.startsWith( QDir::cleanPath( QDir::fromNativeSeparators( root ) ) + QLatin1Char( '/' ), Qt::CaseInsensitive ) )
      return true;
  }
  return false;
}
}

namespace InstallationPackage
{

QString detect()
{
  const QString executable_folder = QCoreApplication::applicationDirPath();
  return fromWindows( executable_folder, setupFolder(), msiFolder(), isUnderProgramFiles( executable_folder ) );
}

} // namespace InstallationPackage
