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

#include "SmartPlayoutFill.h"

#include <algorithm>

SmartPlayoutFill::SmartPlayoutFill( int tick_frames, int margin_frames, int window_msecs )
 : m_tickFrames( std::max( 1, tick_frames ) ),
   m_marginFrames( std::max( 0, margin_frames ) ),
   m_windowMsecs( std::max( 1, window_msecs ) )
{
}

int SmartPlayoutFill::lowestMarginFrames() const noexcept
{
  if( m_history.empty() )
    return 0;
  qint64 lowest = m_history.front().margin;
  for( const Seen& seen : m_history )
    lowest = std::min( lowest, seen.margin );
  return static_cast<int>( lowest + m_offset );
}

void SmartPlayoutFill::notePull( double at_msecs, int frames, int fill_before )
{
  // A short pull left the ring empty, silence played for the rest: the next one finds what the ticks wrote since, no debt.
  const int margin = std::max( 0, fill_before - frames );
  m_history.push_back( Seen{ at_msecs, margin - m_offset } );
  while( static_cast<int>( m_history.size() ) > c_history || at_msecs - m_history.front().atMsecs > 2.0 * m_windowMsecs )
    m_history.pop_front();
  ++m_pullsSinceCorrection;
  if( m_correctedMsecs < 0.0 )
    m_correctedMsecs = at_msecs;
  if( margin < m_marginFrames )
    m_short = true;
}

int SmartPlayoutFill::ticksToWrite( double now_msecs, int free_frames )
{
  const int fit = std::max( 0, free_frames ) / m_tickFrames;
  if( m_short )
  {
    // What the lowest margin lacks, in whole ticks, at once: the device's earliest pull must find its batch.
    m_short = false;
    m_skipDebt = 0;
    const int lacking = std::max( 1, ( m_marginFrames - lowestMarginFrames() + m_tickFrames - 1 ) / m_tickFrames );
    const int ticks = std::min( fit, 1 + lacking );
    m_added += std::max( 0, ticks - 1 );
    m_skipped += ticks == 0 ? 1 : 0;
    m_offset += static_cast<qint64>( ticks - 1 ) * m_tickFrames;
    corrected( now_msecs );
    return ticks;
  }
  if( m_skipDebt > 0 )
  {
    // The rest of a long ring's trim, a tick at a time.
    --m_skipDebt;
    ++m_skipped;
    m_offset -= m_tickFrames;
    if( m_skipDebt == 0 )
      corrected( now_msecs );
    return 0;
  }
  if( fit == 0 )
  {
    // A full ring: the device has stopped taking what it is given.
    ++m_skipped;
    m_offset -= m_tickFrames;
    return 0;
  }
  const bool due = m_correctedMsecs >= 0.0 && now_msecs - m_correctedMsecs >= m_windowMsecs && m_pullsSinceCorrection >= c_minWindowPulls;
  if( due )
  {
    const int lowest = lowestMarginFrames();
    if( lowest >= m_marginFrames + m_tickFrames + m_tickFrames / 2 )
    {
      // Every whole tick above the margin, this one and the next ones: a batch that shrank is trimmed back at once.
      m_skipDebt = ( lowest - m_marginFrames ) / m_tickFrames - 1;
      ++m_skipped;
      m_offset -= m_tickFrames;
      if( m_skipDebt == 0 )
        corrected( now_msecs );
      return 0;
    }
  }
  return 1;
}

void SmartPlayoutFill::newDevice() noexcept
{
  // The old device's margins would hold the ring at its pace for two windows more: an underfed one kept it full.
  m_history.clear();
  m_correctedMsecs = -1.0;
  m_pullsSinceCorrection = 0;
  m_short = false;
  m_skipDebt = 0;
}

void SmartPlayoutFill::corrected( double now_msecs )
{
  m_correctedMsecs = now_msecs;
  m_pullsSinceCorrection = 0;
}
