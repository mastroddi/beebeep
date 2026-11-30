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

#include "ReleaseFile.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QUrl>

namespace
{

constexpr auto c_siteDomain = "beebeep.net";

/** @brief True for an https URL with a host and no user name or password. */
[[nodiscard]] bool isHttpsPage( const QString& page )
{
  const QUrl url( page, QUrl::StrictMode );
  return url.isValid() && url.scheme() == QLatin1String( "https" ) && !url.host().isEmpty() && url.userInfo().isEmpty();
}

/** @brief True for a page on beebeep.net or one of its subdomains. */
[[nodiscard]] bool isOnSite( const QString& page )
{
  const QString host = QUrl( page, QUrl::StrictMode ).host().toLower();
  return host == QLatin1String( c_siteDomain ) || host.endsWith( QLatin1Char( '.' ) + QLatin1String( c_siteDomain ) );
}

/** @brief \p value as a whole number above 0 a double holds exactly; 0 when it is not one. */
[[nodiscard]] qint64 wholeNumberOf( const QJsonValue& value )
{
  const double number = value.toDouble( -1 );
  if( !value.isDouble() || number < 1 || number > 9007199254740991.0 || number != static_cast<double>( static_cast<qint64>( number ) ) )
    return 0;
  return static_cast<qint64>( number );
}

} // namespace

ReleaseFile ReleaseFile::fromJson( const QByteArray& bytes, const QString& platform, bool* ok )
{
  if( ok != nullptr )
    *ok = false;
  if( bytes.size() > c_maxBytes )
    return ReleaseFile();

  QJsonParseError parse_error;
  const QJsonDocument document = QJsonDocument::fromJson( bytes, &parse_error );
  if( parse_error.error != QJsonParseError::NoError || !document.isObject() )
    return ReleaseFile();

  const QJsonObject root = document.object();
  if( root.value( QLatin1String( "kind" ) ).toString() != QLatin1String( c_kind ) )
    return ReleaseFile();

  // A whole number above 0, inside the integers a double holds exactly.
  ReleaseFile file;
  file.m_serial = wholeNumberOf( root.value( QLatin1String( "serial" ) ) );
  if( file.m_serial == 0 )
    return ReleaseFile();
  if( root.contains( QLatin1String( "floorReset" ) ) )
  {
    file.m_floorReset = wholeNumberOf( root.value( QLatin1String( "floorReset" ) ) );
    if( file.m_floorReset == 0 )
      return ReleaseFile();
  }
  if( root.contains( QLatin1String( "onlineKeyRevoked" ) ) )
  {
    const QJsonValue revoked = root.value( QLatin1String( "onlineKeyRevoked" ) );
    if( !revoked.isBool() )
      return ReleaseFile();
    file.m_onlineKeyRevoked = revoked.toBool();
  }
  const QJsonArray releases = root.value( QLatin1String( "releases" ) ).toArray();
  for( const QJsonValue& entry_value : releases )
  {
    const QJsonObject entry = entry_value.toObject();
    if( entry.value( QLatin1String( "platform" ) ).toString() != platform )
      continue;
    const QString version = entry.value( QLatin1String( "version" ) ).toString();
    const QString page = entry.value( QLatin1String( "page" ) ).toString();
    if( version.isEmpty() || !isHttpsPage( page ) )
      return ReleaseFile();
    file.m_version = version;
    file.m_page = page;
    file.m_pageOnSite = isOnSite( page );
    break;
  }

  if( ok != nullptr )
    *ok = true;
  return file;
}

QString ReleaseFile::platformName()
{
#if defined( Q_OS_IOS )
  return QStringLiteral( "ios" );
#elif defined( Q_OS_ANDROID )
  return QStringLiteral( "android" );
#elif defined( Q_OS_MACOS )
  return QStringLiteral( "macos" );
#elif defined( Q_OS_WIN )
  return QStringLiteral( "windows" );
#else
  return QStringLiteral( "linux" );
#endif
}
