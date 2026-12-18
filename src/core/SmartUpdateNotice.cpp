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

#include "SmartUpdateNotice.h"

#include <QVersionNumber>

namespace
{

/** @brief \p text as a version, null unless it is digits and dots throughout (a suffix such as "-beta" makes it none). */
[[nodiscard]] QVersionNumber versionOf( const QString& text )
{
  qsizetype suffix_index = -1;
  const QVersionNumber version = QVersionNumber::fromString( text, &suffix_index );
  return suffix_index == text.size() ? version : QVersionNumber();
}

/**
 * @brief \p text as this build's version: digits and dots, then the build number every build carries ("5.99.1-5051").
 *
 * **Deliberately the build number only**: "-" and digits to the end, ignored -- 5.99.1-5051 is the 5.99.1 the site
 * offers. Any other suffix makes it none, as versionOf() does.
 */
[[nodiscard]] QVersionNumber ownVersionOf( const QString& text )
{
  qsizetype suffix_index = -1;
  const QVersionNumber version = QVersionNumber::fromString( text, &suffix_index );
  if( suffix_index == text.size() )
    return version;
  const QStringView build_number = QStringView( text ).mid( suffix_index );
  if( build_number.size() < 2 || build_number.front() != u'-' )
    return QVersionNumber();
  for( const QChar character : build_number.mid( 1 ) )
  {
    if( !character.isDigit() )
      return QVersionNumber();
  }
  return version;
}

} // namespace

bool SmartUpdateNotice::isNewer( const QString& offered, const QString& own )
{
  const QVersionNumber offered_version = versionOf( offered );
  if( offered_version.isNull() )
    return false;
  const QVersionNumber own_version = ownVersionOf( own );
  return own_version.isNull() || QVersionNumber::compare( offered_version, own_version ) > 0;
}

bool SmartUpdateNotice::isBeta( const QString& version )
{
  const QVersionNumber number = ownVersionOf( version );
  return number.segmentCount() >= 2 && number.minorVersion() % 2 == 1;
}

bool SmartUpdateNotice::offers( const QString& offered, const QString& own )
{
  return isNewer( offered, own ) && ( isBeta( own ) || !isBeta( offered ) );
}

QString SmartUpdateNotice::releaseOf( const QString& own )
{
  const QVersionNumber number = ownVersionOf( own );
  return number.isNull() ? QString() : number.toString();
}

bool SmartUpdateNotice::acceptsSerial( qint64 serial, qint64 highest_accepted ) noexcept
{
  return serial > 0 && serial >= highest_accepted;
}

bool SmartUpdateNotice::checksToday( const QDate& last_check, const QDate& today ) noexcept
{
  return !today.isValid() || last_check != today;
}

bool SmartUpdateNotice::showsBanner( const QString& newer, const QString& dismissed )
{
  if( newer.isEmpty() )
    return false;
  return dismissed.isEmpty() || versionOf( newer ).normalized() != versionOf( dismissed ).normalized();
}
