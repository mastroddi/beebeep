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

#include "SmartCallQuality.h"

#include <algorithm>

SmartCallQuality::SmartCallQuality( const CallConfig& config )
 : m_config( config )
{
}

void SmartCallQuality::addCounters( Direction direction, qint64 now_msecs, qint64 received, qint64 concealed, int target_msecs )
{
  if( direction == Direction::NumDirections )
    return;
  QList<Sample>& samples = m_samples[ static_cast<int>( direction ) ];
  // Counters that went back (a far end that started again) begin a new base.
  if( !samples.isEmpty() && ( received < samples.last().received || concealed < samples.last().concealed ) )
    samples.clear();
  samples.append( Sample{ now_msecs, received, concealed, target_msecs } );
  // The window, and the latest sample before it as its base.
  while( samples.size() >= 2 && samples.at( 1 ).atMsecs <= now_msecs - m_config.qualityWindowMsecs )
    samples.removeFirst();
}

SmartCallQuality::Level SmartCallQuality::directionLevel( const QList<Sample>& samples ) const
{
  if( samples.size() < 2 || samples.last().atMsecs - samples.first().atMsecs < m_config.qualityWindowMsecs / 2 )
    return Level::Unknown;
  const qint64 received = samples.last().received - samples.first().received;
  const qint64 concealed = samples.last().concealed - samples.first().concealed;
  const qint64 due = received + concealed;
  if( due <= 0 )
    return Level::Poor; // half a window and not one frame: nothing is heard (mute and hold still send frames)
  const qint64 concealed_percent = concealed * 100 / due;
  const int target_msecs = samples.last().targetMsecs;
  if( concealed_percent >= m_config.qualityPoorConcealedPercent || target_msecs >= m_config.qualityPoorTargetMsecs )
    return Level::Poor;
  if( concealed_percent >= m_config.qualityFairConcealedPercent || target_msecs >= m_config.qualityFairTargetMsecs )
    return Level::Fair;
  return Level::Good;
}

SmartCallQuality::Level SmartCallQuality::judge( qint64 now_msecs, bool over_tcp )
{
  Level judged = Level::Unknown;
  for( const QList<Sample>& samples : m_samples )
    judged = std::max( judged, directionLevel( samples ) ); // Unknown, Good, Fair, Poor: the worse wins
  if( judged == Level::Unknown )
    return m_shown;
  if( over_tcp )
    judged = std::max( judged, Level::Fair );

  if( m_shown == Level::Unknown || judged >= m_shown )
  {
    m_shown = judged; // the first, the same, or worse: at once
    m_better = Level::Unknown;
    return m_shown;
  }
  if( m_better != judged )
  {
    m_better = judged;
    m_betterSinceMsecs = now_msecs;
  }
  if( now_msecs - m_betterSinceMsecs >= m_config.qualityRecoverMsecs )
  {
    m_shown = judged;
    m_better = Level::Unknown;
  }
  return m_shown;
}

QString SmartCallQuality::levelName( Level level )
{
  switch( level )
  {
  case Level::Good:
    return QStringLiteral( "good" );
  case Level::Fair:
    return QStringLiteral( "fair" );
  case Level::Poor:
    return QStringLiteral( "poor" );
  case Level::Unknown:
    break;
  }
  return QString();
}
