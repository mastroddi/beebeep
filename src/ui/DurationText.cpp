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

#include "DurationText.h"

#include <QCoreApplication>

#include <algorithm>


namespace DurationText
{

QString compact( qint64 msecs )
{
  const qint64 secs = std::max<qint64>( 0, msecs / 1000 );
  const qint64 hours = secs / 3600;
  const qint64 minutes = ( secs / 60 ) % 60;
  const qint64 seconds = secs % 60;
  if( hours > 0 )
    return minutes > 0 ? QCoreApplication::translate( "DurationText", "%1h,%2m", "a length in hours and minutes: 1h,3m" ).arg( hours ).arg( minutes )
                       : QCoreApplication::translate( "DurationText", "%1h", "a length in whole hours: 2h" ).arg( hours );
  if( minutes > 0 )
    return seconds > 0 ? QCoreApplication::translate( "DurationText", "%1m,%2s", "a length in minutes and seconds: 4m,32s" ).arg( minutes ).arg( seconds )
                       : QCoreApplication::translate( "DurationText", "%1m", "a length in whole minutes: 2m" ).arg( minutes );
  return QCoreApplication::translate( "DurationText", "%1s", "a length in seconds: 4s" ).arg( seconds );
}

QString clock( qint64 msecs )
{
  const qint64 secs = std::max<qint64>( 0, msecs / 1000 );
  const qint64 hours = secs / 3600;
  const QString minutes = hours > 0 ? QStringLiteral( "%1" ).arg( ( secs / 60 ) % 60, 2, 10, QLatin1Char( '0' ) ) : QString::number( secs / 60 );
  const QString minutes_seconds = QStringLiteral( "%1:%2" ).arg( minutes ).arg( secs % 60, 2, 10, QLatin1Char( '0' ) );
  return hours > 0 ? QStringLiteral( "%1:%2" ).arg( hours ).arg( minutes_seconds ) : minutes_seconds;
}

} // namespace DurationText
