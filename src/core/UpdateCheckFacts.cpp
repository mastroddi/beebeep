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

#include "UpdateCheckFacts.h"
#include "InstallationPackage.h"

#include <QCoreApplication>
#include <QRegularExpression>
#include <QSysInfo>

namespace
{
const QString c_other = QStringLiteral( "other" );
constexpr int c_firstWindows11Build = 22000;
const QStringList c_packages{ QStringLiteral( "setup" ), QStringLiteral( "msi" ), QStringLiteral( "portable" ), QStringLiteral( "appimage" ),
                              QStringLiteral( "deb" ), QStringLiteral( "tar" ), QStringLiteral( "dmg" ), QStringLiteral( "store" ), QStringLiteral( "apk" ) };

/** @brief The platform this build is for: never QSysInfo::productType(), a Linux distribution's name is not wanted. */
QString operatingSystemOfThisBuild()
{
#if defined( Q_OS_WIN )
  return QStringLiteral( "windows" );
#elif defined( Q_OS_ANDROID )
  return QStringLiteral( "android" );
#elif defined( Q_OS_IOS )
  return QStringLiteral( "ios" );
#elif defined( Q_OS_MACOS )
  return QStringLiteral( "macos" );
#elif defined( Q_OS_LINUX )
  return QStringLiteral( "linux" );
#else
  return c_other;
#endif
}
}

UpdateCheckFacts UpdateCheckFacts::ofThisInstallation( const QString& translation_language )
{
  UpdateCheckFacts facts;
  facts.version = versionFrom( QCoreApplication::applicationVersion() );
  facts.operatingSystem = operatingSystemOfThisBuild();
  facts.operatingSystemVersion = operatingSystemVersionFrom( facts.operatingSystem, QSysInfo::productVersion(), QSysInfo::kernelVersion() );
  facts.architecture = architectureFrom( QSysInfo::currentCpuArchitecture() );
  facts.package = packageFrom( InstallationPackage::detect() );
  facts.language = languageFrom( translation_language );
  return facts;
}

QUrlQuery UpdateCheckFacts::toQuery() const
{
  // Every key with its '=', an empty value too ("osv=" on Linux): a null QString would write the bare key.
  const auto given = []( const QString& value ) { return value.isNull() ? QString( QLatin1String( "" ) ) : value; };
  QUrlQuery query;
  query.addQueryItem( QStringLiteral( "v" ), given( version ) );
  query.addQueryItem( QStringLiteral( "os" ), given( operatingSystem ) );
  query.addQueryItem( QStringLiteral( "osv" ), given( operatingSystemVersion ) );
  query.addQueryItem( QStringLiteral( "arch" ), given( architecture ) );
  query.addQueryItem( QStringLiteral( "pkg" ), given( package ) );
  query.addQueryItem( QStringLiteral( "lang" ), given( language ) );
  return query;
}

QString UpdateCheckFacts::versionFrom( const QString& application_version )
{
  static const QRegularExpression c_version( QStringLiteral( "^\\d{1,3}\\.\\d{1,3}\\.\\d{1,3}(-\\d{1,6})?$" ) );
  return c_version.match( application_version ).hasMatch() ? application_version : c_other;
}

QString UpdateCheckFacts::operatingSystemVersionFrom( const QString& operating_system, const QString& product_version, const QString& kernel_version )
{
  if( operating_system == QLatin1String( "linux" ) )
    return QString(); // a distribution's version says nothing BeeBEEP needs
  if( operating_system == QLatin1String( "windows" ) )
  {
    // "10.0.22631": Windows 11 still says 10.0, its build number tells them apart.
    const QStringList parts = kernel_version.split( QLatin1Char( '.' ) );
    bool major_ok = false;
    bool build_ok = false;
    const int major = parts.value( 0 ).toInt( &major_ok );
    const int build = parts.value( 2 ).toInt( &build_ok );
    if( parts.size() < 3 || !major_ok || !build_ok || major != 10 )
      return c_other;
    return build >= c_firstWindows11Build ? QStringLiteral( "11" ) : QStringLiteral( "10" );
  }
  if( operating_system == QLatin1String( "macos" ) || operating_system == QLatin1String( "ios" ) || operating_system == QLatin1String( "android" ) )
  {
    static const QRegularExpression c_major( QStringLiteral( "^(\\d{1,3})(\\.|$)" ) );
    const QRegularExpressionMatch match = c_major.match( product_version );
    return match.hasMatch() ? match.captured( 1 ) : c_other;
  }
  return c_other;
}

QString UpdateCheckFacts::architectureFrom( const QString& cpu_architecture )
{
  if( cpu_architecture == QLatin1String( "x86_64" ) )
    return QStringLiteral( "x64" );
  if( cpu_architecture == QLatin1String( "arm64" ) )
    return QStringLiteral( "arm64" );
  return c_other;
}

QString UpdateCheckFacts::packageFrom( const QString& package_kind )
{
  return c_packages.contains( package_kind ) ? package_kind : c_other;
}

QString UpdateCheckFacts::languageFrom( const QString& translation_language )
{
  if( translation_language.isEmpty() )
    return QStringLiteral( "en" ); // no translation: the source's English
  QString code = translation_language;
  code.replace( QLatin1Char( '_' ), QLatin1Char( '-' ) );
  static const QRegularExpression c_language( QStringLiteral( "^[a-z]{2,3}(-[A-Z]{2}|-[A-Z][a-z]{3})?$" ) );
  return c_language.match( code ).hasMatch() ? code : c_other;
}
