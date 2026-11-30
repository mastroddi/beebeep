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

#include "SmartCallPacketTime.h"

#include <algorithm>

SmartCallPacketTime::SmartCallPacketTime( const CallConfig& config )
  : m_config( config )
  , m_startMsecs( config.encoder.clamped().frameMsecs )
  , m_packetMsecs( m_startMsecs )
  , m_holdMsecs( config.packetTimeHoldMsecs )
{
}

bool SmartCallPacketTime::canLengthen() const noexcept
{
  return adapting() && m_packetMsecs + m_config.packetTimeStepMsecs <= m_config.packetTimeMaxMsecs;
}

void SmartCallPacketTime::setFarEndFollows()
{
  if( m_farEndFollows )
    return;
  m_farEndFollows = true;
  restart();
}

void SmartCallPacketTime::restart()
{
  m_samples.clear();
  m_cleanSinceMsecs = -1;
}

void SmartCallPacketTime::change( int packet_msecs )
{
  m_packetMsecs = packet_msecs;
  restart(); // the next decision reads only what the far end heard after this one
}

bool SmartCallPacketTime::addStats( qint64 now_msecs, qint64 received, qint64 lost, qint64 late, int target_msecs )
{
  if( !adapting() )
    return false;

  if( !m_samples.isEmpty() )
  {
    const Sample& latest = m_samples.constLast();
    if( received < latest.received || lost < latest.lost || late < latest.late || now_msecs < latest.atMsecs )
      restart();
  }
  m_samples.append( Sample{ now_msecs, received, lost, late, target_msecs } );
  // Keep one sample at or before the window's start as the base.
  while( m_samples.size() > 2 && m_samples.at( 1 ).atMsecs <= now_msecs - m_config.packetTimeWindowMsecs )
    m_samples.removeFirst();

  // A step back that held this long with no step longer: the network is fine there, and the hold returns to its base.
  if( m_holdMsecs > m_config.packetTimeHoldMsecs && m_lastBackMsecs >= 0 && m_lastLongerMsecs < m_lastBackMsecs
      && now_msecs - m_lastBackMsecs >= m_config.packetTimeHoldMaxMsecs )
    m_holdMsecs = m_config.packetTimeHoldMsecs;

  const Sample& base = m_samples.constFirst();
  if( now_msecs - base.atMsecs < m_config.packetTimeWindowMsecs )
    return false; // not a whole window yet

  const qint64 lost_in_window = ( lost - base.lost ) + ( late - base.late );
  const qint64 due = ( received - base.received ) + ( lost - base.lost );
  const double loss_percent = due > 0 ? 100.0 * static_cast<double>( lost_in_window ) / static_cast<double>( due ) : 0.0;
  const int queue_msecs = target_msecs - m_packetMsecs;
  const int step = m_config.packetTimeStepMsecs;

  if( queue_msecs >= m_config.packetTimeLongerQueueMsecs )
  {
    if( m_packetMsecs + step > m_config.packetTimeMaxMsecs )
    {
      m_cleanSinceMsecs = -1;
      return false; // the longest already: the bitrate answers now
    }
    // The network undid a step back: wait longer before the next one.
    if( m_lastBackMsecs >= 0 && now_msecs - m_lastBackMsecs <= 2 * m_holdMsecs )
      m_holdMsecs = std::min<qint64>( 2 * m_holdMsecs, std::max( m_config.packetTimeHoldMaxMsecs, m_config.packetTimeHoldMsecs ) );
    m_lastLongerMsecs = now_msecs;
    change( m_packetMsecs + step );
    return true;
  }

  const bool calm = queue_msecs < m_config.packetTimeCalmQueueMsecs;
  if( calm && loss_percent >= m_config.packetTimeShorterLossPercent )
  {
    m_cleanSinceMsecs = -1;
    if( m_packetMsecs - step < m_startMsecs )
      return false;
    m_lastBackMsecs = now_msecs;
    change( m_packetMsecs - step );
    return true;
  }

  const bool clean = calm && loss_percent < m_config.bitrateUpLossPercent;
  if( !clean )
  {
    m_cleanSinceMsecs = -1;
    return false;
  }
  if( m_cleanSinceMsecs < 0 )
  {
    m_cleanSinceMsecs = now_msecs;
    return false;
  }
  if( now_msecs - m_cleanSinceMsecs < m_holdMsecs || m_packetMsecs - step < m_startMsecs )
    return false;
  m_lastBackMsecs = now_msecs;
  change( m_packetMsecs - step );
  return true;
}
