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


#include "MiniAppViewBackend.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLibraryInfo>

#include <algorithm>

#if defined( Q_OS_WIN )
#include <QSettings>
#include <qt_windows.h>
#elif defined( Q_OS_MACOS )
#include <mach-o/dyld.h>
#endif

namespace
{
/** What an EdgeUpdate client's `pv` says once its product is uninstalled. */
constexpr auto c_uninstalledVersion = "0.0.0.0";
#if defined( Q_OS_WIN )
/** The WebView2 runtime's EdgeUpdate client, the same id on every machine; its `pv` value is the installed version. */
constexpr auto c_webView2ClientKey = "Microsoft\\EdgeUpdate\\Clients\\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}";
#endif

/** True when plugins_folder's `webview/` holds a backend's library: `libqtwebview_*` on Linux and macOS, `qtwebview_*` on Windows. */
bool hasBackendFile( const QString& plugins_folder )
{
  const QDir webview( QDir( plugins_folder ).filePath( QStringLiteral( "webview" ) ) );
  return !webview.entryList( { QStringLiteral( "libqtwebview_*" ), QStringLiteral( "qtwebview_*" ) }, QDir::Files ).isEmpty();
}

#if !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
/** The running executable's folder, without a QCoreApplication. */
QString executableFolder()
{
#if defined( Q_OS_WIN )
  QString path( 32768, Qt::Uninitialized );
  const DWORD length = GetModuleFileNameW( nullptr, reinterpret_cast<wchar_t*>( path.data() ), DWORD( path.size() ) );
  path.truncate( qsizetype( length ) );
  return path.isEmpty() ? QString() : QFileInfo( QDir::fromNativeSeparators( path ) ).absolutePath();
#elif defined( Q_OS_MACOS )
  uint32_t size = 0;
  _NSGetExecutablePath( nullptr, &size );
  QByteArray path( qsizetype( size ), '\0' );
  if( _NSGetExecutablePath( path.data(), &size ) != 0 )
    return QString();
  return QFileInfo( QString::fromUtf8( path.constData() ) ).absolutePath();
#else
  return QFileInfo( QFile::symLinkTarget( QStringLiteral( "/proc/self/exe" ) ) ).absolutePath();
#endif
}
#endif

#if defined( Q_OS_WIN )
/** The runtime's `pv` in the three places it may be registered: the machine's 32-bit and 64-bit hives, the user's. */
QStringList registeredWebView2Versions()
{
  QStringList versions;
  for( const char* root : { "HKEY_LOCAL_MACHINE\\SOFTWARE\\WOW6432Node\\", "HKEY_LOCAL_MACHINE\\SOFTWARE\\", "HKEY_CURRENT_USER\\Software\\" } )
  {
    const QSettings client( QLatin1String( root ) + QLatin1String( c_webView2ClientKey ), QSettings::NativeFormat );
    versions.append( client.value( QStringLiteral( "pv" ) ).toString() );
  }
  return versions;
}
#endif
} // anonymous namespace

QStringList MiniAppViewBackend::pluginFolders( const QString& qt_plugins_folder, const QString& executable_folder )
{
  QStringList folders;
  if( !qt_plugins_folder.isEmpty() )
    folders.append( qt_plugins_folder );
  if( !executable_folder.isEmpty() )
    folders.append( QDir( executable_folder ).filePath( QStringLiteral( "plugins" ) ) );
  return folders;
}

bool MiniAppViewBackend::isBackendIn( const QStringList& plugin_folders )
{
  return std::any_of( plugin_folders.cbegin(), plugin_folders.cend(), hasBackendFile );
}

bool MiniAppViewBackend::isWebEngineBackendIn( const QStringList& plugin_folders )
{
  return std::any_of( plugin_folders.cbegin(), plugin_folders.cend(), []( const QString& folder )
  {
    if( !hasBackendFile( folder ) )
      return false;
    const QDir tree( QDir( folder ).filePath( QStringLiteral( ".." ) ) );
    return QFile::exists( tree.filePath( QStringLiteral( "lib/libQt6WebEngineCore.so.6" ) ) )
        && QFile::exists( tree.filePath( QStringLiteral( "libexec/QtWebEngineProcess" ) ) );
  } );
}

bool MiniAppViewBackend::hasWebView2Runtime( const QStringList& registered_versions, const QString& override_folder )
{
  // **Deliberately the override first and alone**: it replaces the installed runtime for every view of the process, while
  // the registry still names the installed one -- an empty folder there gives a blank page whatever `pv` says.
  if( !override_folder.isEmpty() )
    return QFileInfo( QDir( override_folder ).filePath( QStringLiteral( "msedgewebview2.exe" ) ) ).isFile();
  return std::any_of( registered_versions.cbegin(), registered_versions.cend(), []( const QString& version )
  {
    return !version.isEmpty() && version != QLatin1String( c_uninstalledVersion );
  } );
}

MiniAppViewBackend::Availability MiniAppViewBackend::availability()
{
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
  return Availability::Available; // the system's own view, always there
#else
  const QString executable_folder = executableFolder();
  QStringList folders = pluginFolders( QLibraryInfo::path( QLibraryInfo::PluginsPath ), executable_folder );
#if defined( Q_OS_LINUX )
  return isWebEngineBackendIn( folders ) ? Availability::Available : Availability::NoBackend;
#else
#if defined( Q_OS_MACOS )
  if( !executable_folder.isEmpty() )
    folders.append( QDir::cleanPath( QDir( executable_folder ).filePath( QStringLiteral( "../PlugIns" ) ) ) ); // inside an app bundle
#endif
  if( !isBackendIn( folders ) )
    return Availability::NoBackend;
#if defined( Q_OS_WIN )
  if( !hasWebView2Runtime( registeredWebView2Versions(), qEnvironmentVariable( "WEBVIEW2_BROWSER_EXECUTABLE_FOLDER" ) ) )
    return Availability::NoWebView2;
#endif
  return Availability::Available;
#endif
#endif
}
