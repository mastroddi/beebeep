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

#include "SmartDeviceBuffer.h"
#include "AudioPipelineFormat.h"

#include <algorithm>

SmartDeviceBuffer::SmartDeviceBuffer( int window_msecs, int below_percent, int max_msecs, int first_window_msecs, int min_deliveries,
                                      int burst_gap_msecs )
 : m_windowMsecs( std::max( 1, window_msecs ) ),
   m_firstWindowMsecs( std::max( 1, first_window_msecs ) ),
   m_belowPercent( std::clamp( below_percent, 1, 99 ) ),
   m_maxMsecs( std::max( 1, max_msecs ) ),
   m_minDeliveries( std::max( 1, min_deliveries ) ),
   m_burstGapMsecs( std::max( 0, burst_gap_msecs ) )
{
}

void SmartDeviceBuffer::started( double now_msecs, int buffer_msecs )
{
  m_bufferMsecs = buffer_msecs;
  m_started = true;
  m_startMsecs = now_msecs;
  m_judgedMsecs = now_msecs;
  m_startFrames = 0;
  m_moving = false;
  m_judgedOnce = false;
  m_startedMsecs = now_msecs;
  m_delivered = false;
  m_framesAfterEdge = 0;
  m_deliveriesAfterEdge = 0;
  m_intervalsCount = 0;
}

void SmartDeviceBuffer::noteDelivery( double now_msecs, int frames )
{
  // One taken before the (re)start, told late (a speaker's pull drained after it), is the old stream's.
  if( !m_started || frames <= 0 || now_msecs < m_startedMsecs )
    return;
  if( !m_delivered )
  {
    // The edge: what it brings was gathered before this moment, so only what comes after counts against the time.
    m_delivered = true;
    m_edgeMsecs = now_msecs;
    m_burstMsecs = now_msecs;
    m_lastDeliveryMsecs = now_msecs;
    return;
  }
  // A sound server may hand one quantum over in reads back to back: one batch, one interval.
  const bool same_burst = now_msecs - m_lastDeliveryMsecs < m_burstGapMsecs;
  m_lastDeliveryMsecs = now_msecs;
  if( same_burst && m_deliveriesAfterEdge == 0 )
    return; // still the edge's batch
  m_framesAfterEdge += frames;
  if( same_burst )
    return;
  m_intervals[ static_cast<size_t>( m_intervalsCount % c_intervalsKept ) ] = now_msecs - m_burstMsecs;
  ++m_intervalsCount;
  m_burstMsecs = now_msecs;
  ++m_deliveriesAfterEdge;
}

double SmartDeviceBuffer::medianIntervalMsecs() const
{
  const int kept = std::min( m_intervalsCount, c_intervalsKept );
  if( kept <= 0 )
    return 0.0;
  std::array<double, c_intervalsKept> sorted = m_intervals;
  const auto middle = sorted.begin() + kept / 2;
  std::nth_element( sorted.begin(), middle, sorted.begin() + kept );
  return *middle;
}

int SmartDeviceBuffer::grownBufferMsecs( double now_msecs, qint64 frames_since_start, int batch_frames )
{
  if( !m_started )
    return 0;
  if( !m_moving )
  {
    // The rate counts from the first time the device is seen moving: its stream's opening is no underfeeding.
    if( frames_since_start <= 0 )
      return 0;
    m_moving = true;
    m_startMsecs = now_msecs;
    m_judgedMsecs = now_msecs;
    m_startFrames = frames_since_start;
    m_judgedFrames = frames_since_start;
    return 0;
  }
  if( now_msecs - m_judgedMsecs < ( m_judgedOnce ? m_windowMsecs : m_firstWindowMsecs ) )
    return 0;
  m_judgedMsecs = now_msecs;
  m_judgedOnce = true;
  const bool stalled = frames_since_start == m_judgedFrames;
  m_judgedFrames = frames_since_start;
  if( stalled )
    return 0; // stopped or stalled since the last judgement: the stopped handler's business, a larger buffer cures nothing
  const double elapsed = now_msecs - m_startMsecs;
  const double moved = static_cast<double>( frames_since_start - m_startFrames );
  const double real_time = elapsed * AudioPipelineFormat::c_framesPerMsec;
  m_lastRatePercent = 100.0 * moved / real_time;
  const bool short_even_by_a_batch = 100.0 * ( moved + std::max( 0, batch_frames ) ) / real_time < m_belowPercent;
  const double delivered_span = m_lastDeliveryMsecs - m_edgeMsecs;
  const bool short_by_deliveries = m_deliveriesAfterEdge >= m_minDeliveries && delivered_span > 0.0
                                   && 100.0 * static_cast<double>( m_framesAfterEdge ) / ( delivered_span * AudioPipelineFormat::c_framesPerMsec )
                                        < m_belowPercent;
  if( moved <= 0.0 || !( short_even_by_a_batch || short_by_deliveries ) || m_bufferMsecs >= m_maxMsecs )
    return 0;
  ++m_growths;
  int grown = std::max( 1, m_bufferMsecs ) * 2;
  if( short_by_deliveries )
  {
    // One step to a buffer that holds a whole period of the server's, not one doubling per judgement.
    const double period_msecs = medianIntervalMsecs();
    while( grown < period_msecs && grown < m_maxMsecs )
      grown *= 2;
  }
  return std::min( m_maxMsecs, grown );
}
