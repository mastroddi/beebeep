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


#include "SmartAutoAccept.h"

#include <QLatin1StringView>

#include <algorithm>
#include <array>

namespace
{

// Programs, scripts, installers, and the shell's files that point somewhere else. Lower case, no dot.
constexpr std::array c_typesThatWait{
  // Windows programs and scripts
  QLatin1StringView( "exe" ), QLatin1StringView( "com" ), QLatin1StringView( "scr" ), QLatin1StringView( "pif" ),
  QLatin1StringView( "cpl" ), QLatin1StringView( "msi" ), QLatin1StringView( "msp" ), QLatin1StringView( "bat" ),
  QLatin1StringView( "cmd" ), QLatin1StringView( "ps1" ), QLatin1StringView( "vbs" ), QLatin1StringView( "vbe" ),
  QLatin1StringView( "js" ), QLatin1StringView( "jse" ), QLatin1StringView( "wsf" ), QLatin1StringView( "wsh" ),
  QLatin1StringView( "hta" ), QLatin1StringView( "reg" ), QLatin1StringView( "jar" ),
  QLatin1StringView( "appref-ms" ), QLatin1StringView( "application" ),
  // Windows: what a double-click or the shell's own verb runs (help with script, a console snap-in, a scriptlet's Register,
  // an INF's Install, a troubleshooter, a package installer, an Excel add-in: native code)
  QLatin1StringView( "chm" ), QLatin1StringView( "msc" ), QLatin1StringView( "sct" ), QLatin1StringView( "wsc" ),
  QLatin1StringView( "inf" ), QLatin1StringView( "diagcab" ), QLatin1StringView( "msix" ), QLatin1StringView( "msixbundle" ),
  QLatin1StringView( "appx" ), QLatin1StringView( "appxbundle" ), QLatin1StringView( "xll" ),
  // Windows disk images: mounted at a double-click, and what is inside need not carry the mark the image had
  QLatin1StringView( "iso" ), QLatin1StringView( "img" ), QLatin1StringView( "vhd" ), QLatin1StringView( "vhdx" ),
  // Windows shell files: a link, an icon or a search somewhere else
  QLatin1StringView( "url" ), QLatin1StringView( "website" ), QLatin1StringView( "lnk" ), QLatin1StringView( "scf" ),
  QLatin1StringView( "library-ms" ), QLatin1StringView( "searchconnector-ms" ), QLatin1StringView( "settingcontent-ms" ),
  QLatin1StringView( "theme" ), QLatin1StringView( "themepack" ), QLatin1StringView( "desktopthemepack" ),
  // A shell script: Git for Windows runs it at a double-click
  QLatin1StringView( "sh" ),
  // Linux and macOS: a launcher, a script Terminal runs, an installer, a mounted image, a Terminal profile that may run a
  // command, a link to a page, a server or a local file
  QLatin1StringView( "desktop" ), QLatin1StringView( "command" ), QLatin1StringView( "app" ), QLatin1StringView( "pkg" ),
  QLatin1StringView( "dmg" ), QLatin1StringView( "terminal" ), QLatin1StringView( "webloc" ), QLatin1StringView( "inetloc" ),
  QLatin1StringView( "fileloc" )
};

constexpr QLatin1StringView c_desktopIni( "desktop.ini" );

QString trimmedAsWindowsReadsIt( const QString& file_name )
{
  qsizetype end = file_name.size();
  while( end > 0 && ( file_name.at( end - 1 ) == QLatin1Char( '.' ) || file_name.at( end - 1 ) == QLatin1Char( ' ' ) ) )
    --end;
  return file_name.left( end ).toLower();
}

} // anonymous namespace

SmartAutoAccept::Decision SmartAutoAccept::decide( const QString& file_name, qint64 file_size, bool is_voice_message, bool from_contact, int max_size_mib )
{
  if( is_voice_message )
    return Decision::Download;
  if( !from_contact )
    return Decision::WaitStranger;
  if( max_size_mib > 0 && file_size > static_cast<qint64>( max_size_mib ) * 1024 * 1024 )
    return Decision::WaitTooLarge;
  if( typeWaitsForATap( file_name ) )
    return Decision::WaitType;
  return Decision::Download;
}

bool SmartAutoAccept::typeWaitsForATap( const QString& file_name )
{
  const QString name = trimmedAsWindowsReadsIt( file_name );
  if( name == c_desktopIni )
    return true;
  const qsizetype dot = name.lastIndexOf( QLatin1Char( '.' ) );
  if( dot < 0 )
    return false;
  const QStringView suffix = QStringView( name ).mid( dot + 1 );
  return std::any_of( c_typesThatWait.begin(), c_typesThatWait.end(), [ suffix ]( QLatin1StringView type ) { return suffix == type; } );
}
