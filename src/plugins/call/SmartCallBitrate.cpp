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

#include "SmartCallBitrate.h"
#include "OpusEncoderConfig.h"

#include <algorithm>
#include <cmath>

SmartCallBitrate::SmartCallBitrate( const CallConfig& config )
  : m_config( config )
  , m_bitrateBps( config.encoder.bitrateBps )
  , m_lossPercent( config.encoder.expectedLossPercent )
{
}

int SmartCallBitrate::restingLossPercent() const noexcept
{
  return m_config.encoder.expectedLossPercent;
}

void SmartCallBitrate::restart()
{
  m_samples.clear();
  m_cleanSinceMsecs = -1;
  m_lowerLossSinceMsecs = -1;
}

bool SmartCallBitrate::setOverTcp( bool over_tcp )
{
  if( !m_config.bitrateAdapt || over_tcp == m_overTcp )
    return false;
  m_overTcp = over_tcp;
  restart();
  const int previous = m_lossPercent;
  m_lossPercent = m_overTcp ? 0 : restingLossPercent();
  return m_lossPercent != previous;
}

bool SmartCallBitrate::addStats( qint64 now_msecs, qint64 received, qint64 lost, qint64 late, int target_msecs, bool may_lower_on_queue )
{
  if( !m_config.bitrateAdapt )
    return false;

  if( !m_samples.isEmpty() )
  {
    const Sample& latest = m_samples.constLast();
    if( received < latest.received || lost < latest.lost || late < latest.late || now_msecs < latest.atMsecs )
      restart();
  }
  m_samples.append( Sample{ now_msecs, received, lost, late, target_msecs } );
  // Keep one sample at or before the window's start as the base.
  while( m_samples.size() > 2 && m_samples.at( 1 ).atMsecs <= now_msecs - m_config.bitrateWindowMsecs )
    m_samples.removeFirst();

  const Sample& base = m_samples.constFirst();
  if( now_msecs - base.atMsecs < m_config.bitrateWindowMsecs )
    return false; // not a whole window yet

  const qint64 lost_in_window = ( lost - base.lost ) + ( late - base.late );
  const qint64 due = ( received - base.received ) + ( lost - base.lost );
  const double loss_percent = due > 0 ? 100.0 * static_cast<double>( lost_in_window ) / static_cast<double>( due ) : 0.0;
  const int previous_bitrate = m_bitrateBps;
  const int previous_loss = m_lossPercent;

  // The protection, for random loss: up at once, down after the hold.
  if( !m_overTcp )
  {
    const int wanted = std::clamp( std::max( restingLossPercent(), static_cast<int>( std::ceil( loss_percent ) ) ), 0, OpusEncoderConfig::c_maxExpectedLossPercent );
    if( wanted >= m_lossPercent )
    {
      m_lossPercent = wanted;
      m_lowerLossSinceMsecs = -1;
    }
    else if( m_lowerLossSinceMsecs < 0 )
      m_lowerLossSinceMsecs = now_msecs;
    else if( now_msecs - m_lowerLossSinceMsecs >= m_config.bitrateUpHoldMsecs )
    {
      m_lossPercent = wanted;
      m_lowerLossSinceMsecs = -1;
    }
  }

  // The bitrate, for a queue: down at once, up slowly.
  // A queue the packet time still answers lowers nothing; a loss this heavy always does.
  const bool queue = ( may_lower_on_queue && target_msecs >= m_config.bitrateDownTargetMsecs ) || loss_percent >= m_config.bitrateDownLossPercent;
  const bool clean = loss_percent < m_config.bitrateUpLossPercent && target_msecs < m_config.bitrateUpTargetMsecs;
  if( queue )
  {
    m_cleanSinceMsecs = -1;
    if( m_lastDownMsecs < 0 || now_msecs - m_lastDownMsecs >= m_config.bitrateDownGapMsecs )
    {
      // The floor never above the ceiling: a configured bitrate below bitrateMinBps is kept as it is.
      m_bitrateBps = std::max( std::min( m_config.bitrateMinBps, m_config.encoder.bitrateBps ), m_bitrateBps * m_config.bitrateDownPercent / 100 );
      m_lastDownMsecs = now_msecs;
    }
  }
  else if( !clean )
    m_cleanSinceMsecs = -1;
  else if( m_cleanSinceMsecs < 0 )
    m_cleanSinceMsecs = now_msecs;
  else if( now_msecs - m_cleanSinceMsecs >= m_config.bitrateUpHoldMsecs && m_bitrateBps < m_config.encoder.bitrateBps )
  {
    m_bitrateBps = std::min( m_config.encoder.bitrateBps, m_bitrateBps + m_config.bitrateUpStepBps );
    m_cleanSinceMsecs = now_msecs;
  }

  return m_bitrateBps != previous_bitrate || m_lossPercent != previous_loss;
}
