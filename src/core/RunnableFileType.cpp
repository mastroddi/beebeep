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

#include "RunnableFileType.h"

#include <QFileInfo>
#include <QSet>

namespace
{

/** What runs or installs when opened, on Windows, macOS, Linux, Android or iOS. */
const QSet<QString> c_runsOrInstalls = {
  // Windows: programs, scripts, installers, shortcuts, the shell's own files.
  QStringLiteral( "exe" ), QStringLiteral( "com" ), QStringLiteral( "bat" ), QStringLiteral( "cmd" ), QStringLiteral( "pif" ),
  QStringLiteral( "scr" ), QStringLiteral( "cpl" ), QStringLiteral( "msi" ), QStringLiteral( "msp" ), QStringLiteral( "msc" ),
  QStringLiteral( "lnk" ), QStringLiteral( "url" ), QStringLiteral( "scf" ), QStringLiteral( "inf" ), QStringLiteral( "reg" ),
  QStringLiteral( "hta" ), QStringLiteral( "chm" ), QStringLiteral( "jar" ), QStringLiteral( "appref-ms" ), QStringLiteral( "application" ),
  QStringLiteral( "vbs" ), QStringLiteral( "vbe" ), QStringLiteral( "js" ), QStringLiteral( "jse" ), QStringLiteral( "wsf" ),
  QStringLiteral( "wsh" ), QStringLiteral( "ps1" ), QStringLiteral( "psm1" ), QStringLiteral( "msix" ), QStringLiteral( "msixbundle" ),
  QStringLiteral( "appx" ), QStringLiteral( "appxbundle" ), QStringLiteral( "appinstaller" ), QStringLiteral( "library-ms" ),
  QStringLiteral( "search-ms" ), QStringLiteral( "settingcontent-ms" ), QStringLiteral( "diagcab" ),
  // Disk images, which mount and may run.
  QStringLiteral( "iso" ), QStringLiteral( "img" ), QStringLiteral( "vhd" ), QStringLiteral( "vhdx" ),
  // macOS.
  QStringLiteral( "command" ), QStringLiteral( "terminal" ), QStringLiteral( "tool" ), QStringLiteral( "app" ), QStringLiteral( "pkg" ),
  QStringLiteral( "mpkg" ), QStringLiteral( "dmg" ), QStringLiteral( "scpt" ), QStringLiteral( "workflow" ),
  // Linux.
  QStringLiteral( "sh" ), QStringLiteral( "desktop" ), QStringLiteral( "run" ), QStringLiteral( "bin" ), QStringLiteral( "deb" ),
  QStringLiteral( "rpm" ), QStringLiteral( "appimage" ), QStringLiteral( "snap" ), QStringLiteral( "flatpakref" ),
  // Android.
  QStringLiteral( "apk" ), QStringLiteral( "xapk" ), QStringLiteral( "aab" )
};

} // anonymous namespace

namespace RunnableFileType
{

bool isRunnable( const QString& file_path )
{
  QString name = QFileInfo( file_path ).fileName();
  while( name.endsWith( QLatin1Char( '.' ) ) || name.endsWith( QLatin1Char( ' ' ) ) )
    name.chop( 1 );
  const qsizetype dot = name.lastIndexOf( QLatin1Char( '.' ) );
  if( dot < 0 || dot == name.size() - 1 )
    return false;
  return c_runsOrInstalls.contains( name.mid( dot + 1 ).toLower() );
}

} // namespace RunnableFileType
