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

#include "JitterBuffer.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace
{
/** Opus's longest packet: no frame lasts longer. */
constexpr int c_maxFrameMsecs = 120;
} // anonymous namespace

JitterBuffer::JitterBuffer( const JitterBufferConfig& config, AudioClock clock )
 : m_config( config.clamped() ),
   m_clock( std::move( clock ) )
{
  reset();
}

void JitterBuffer::reset()
{
  m_frames.clear();
  m_frameMsecs = m_config.frameMsecs;
  m_hasReference = false;
  m_highestSequence = 0;
  m_started = false;
  m_hasNextPlay = false;
  m_nextPlay = 0;
  m_dryConceals = 0;
  m_transits.clear();
  m_variations.clear();
  m_variations.reserve( static_cast<size_t>( m_config.windowFrames ) );
  m_hasPreviousTransit = false;
  m_previousTransit = 0;
  m_relearning = false;
  m_targetMsecs = m_config.initialMsecs;
  m_measuredTargetMsecs = m_config.initialMsecs;
  m_targetChangedAt = m_clock();
  forgetFollowing();
  m_counters = JitterBufferCounters();
}

void JitterBuffer::restartStatistics()
{
  m_transits.clear();
  m_hasPreviousTransit = false;
  m_relearning = true;
  ++m_counters.pathChanges;
}

void JitterBuffer::forgetFollowing() noexcept
{
  m_excessSince = -1;
  m_excessLowest = 0;
  m_deficitSince = -1;
  m_draining = false;
  m_drainFrames = 0;
  m_swingSince = -1;
  m_swingLowest = 0;
  m_swingHighest = 0;
}

qint64 JitterBuffer::extend( quint32 sequence ) noexcept
{
  if( !m_hasReference )
  {
    m_hasReference = true;
    m_highestSequence = sequence;
    return sequence;
  }
  // Serial-number arithmetic: the nearest value to the highest seen whose
  // low 32 bits are this sequence, so a wrap past 2^32 keeps counting up.
  const qint32 delta = static_cast<qint32>( sequence - static_cast<quint32>( m_highestSequence ) );
  const qint64 extended = m_highestSequence + delta;
  m_highestSequence = std::max( m_highestSequence, extended );
  return extended;
}

void JitterBuffer::insert( quint32 sequence, qint64 sender_msecs, const QByteArray& payload )
{
  insert( sequence, sender_msecs, payload, m_clock() );
}

void JitterBuffer::insert( quint32 sequence, qint64 sender_msecs, const QByteArray& payload, qint64 arrival_msecs, int duration_msecs )
{
  const qint64 highest_before = m_highestSequence;
  const bool had_reference = m_hasReference;
  const qint64 extended = extend( sequence );
  ++m_counters.received;
  // The newest frame says what a frame lasts now: a sender that changed its duration changed it from that frame on.
  if( duration_msecs > 0 && ( !had_reference || extended > highest_before ) )
    m_frameMsecs = std::clamp( duration_msecs, 1, c_maxFrameMsecs );
  const int msecs = duration_msecs > 0 ? std::clamp( duration_msecs, 1, c_maxFrameMsecs ) : m_frameMsecs;
  // Relearning a new path: a frame a newer one overtook came the old way, and teaches nothing of this one.
  if( !m_relearning || !had_reference || extended > highest_before )
    learnDelay( arrival_msecs - sender_msecs, arrival_msecs );

  if( m_hasNextPlay && extended < m_nextPlay )
  {
    ++m_counters.late;
    return;
  }
  if( m_frames.contains( extended ) )
  {
    ++m_counters.duplicate;
    return;
  }
  if( had_reference && extended < highest_before )
    ++m_counters.reordered;
  m_frames.emplace( extended, Held{ payload, msecs } );

  while( static_cast<int>( m_frames.size() ) > m_config.maxFrames )
  {
    const qint64 oldest = m_frames.begin()->first;
    m_frames.erase( m_frames.begin() );
    ++m_counters.overflowed;
    if( m_hasNextPlay && oldest >= m_nextPlay )
      m_nextPlay = oldest + 1;
  }
}

void JitterBuffer::learnDelay( qint64 transit_msecs, qint64 now )
{
  if( m_hasPreviousTransit && std::llabs( transit_msecs - m_previousTransit ) > m_config.clockJumpMsecs )
  {
    // The sender's clock moved, not the network: what was learnt against
    // the old clock would read as a huge delay variation for a whole window.
    m_transits.clear();
    ++m_counters.clockJumps;
  }
  m_previousTransit = transit_msecs;
  m_hasPreviousTransit = true;
  m_transits.push_back( transit_msecs );
  while( static_cast<int>( m_transits.size() ) > m_config.windowFrames )
    m_transits.pop_front();

  const qint64 lowest = *std::min_element( m_transits.begin(), m_transits.end() );
  // The variations relative to the lowest, in a vector kept between calls:
  // no allocation per arrival.
  std::vector<qint64>& variations = m_variations;
  variations.clear();
  for( qint64 transit : m_transits )
    variations.push_back( transit - lowest );
  const size_t index = static_cast<size_t>( std::ceil( 0.95 * static_cast<double>( variations.size() ) ) ) - 1;
  std::nth_element( variations.begin(), variations.begin() + static_cast<long long>( index ), variations.end() );
  const qint64 measured = variations[index] + m_frameMsecs;
  m_measuredTargetMsecs = static_cast<int>( std::clamp<qint64>( measured, m_config.minMsecs, m_config.maxMsecs ) );

  if( m_relearning )
  {
    // A new path: its own window is all there is to know, so the target is its measurement until the window is full.
    m_relearning = static_cast<int>( m_transits.size() ) < m_config.windowFrames;
    m_targetMsecs = m_measuredTargetMsecs;
    m_targetChangedAt = now;
  }
  else if( m_measuredTargetMsecs > m_targetMsecs )
  {
    m_targetMsecs = m_measuredTargetMsecs;
    m_targetChangedAt = now;
  }
  else
  {
    lowerTargetIfDue( now );
  }
}

void JitterBuffer::lowerTargetIfDue( qint64 now )
{
  if( m_measuredTargetMsecs >= m_targetMsecs || now - m_targetChangedAt < m_config.lowerAfterMsecs )
    return;
  m_targetMsecs = std::max( m_measuredTargetMsecs, m_targetMsecs - m_config.lowerStepMsecs );
  m_targetChangedAt = now;
}

int JitterBuffer::depthMsecs() const noexcept
{
  if( m_frames.empty() )
    return 0;
  const qint64 first = m_started ? m_nextPlay : m_frames.begin()->first;
  const qint64 newest = m_frames.rbegin()->first;
  if( newest < first )
    return 0;
  // Media time: each held frame its own duration, a gap the newest's.
  qint64 held_msecs = 0;
  qint64 held_count = 0;
  for( auto it = m_frames.lower_bound( first ); it != m_frames.end(); ++it )
  {
    held_msecs += it->second.msecs;
    ++held_count;
  }
  return static_cast<int>( held_msecs + ( newest - first + 1 - held_count ) * m_frameMsecs );
}

JitterBufferCounters JitterBuffer::counters() const noexcept
{
  JitterBufferCounters counters = m_counters;
  counters.targetMsecs = m_targetMsecs;
  counters.depthMsecs = depthMsecs();
  return counters;
}

bool JitterBuffer::startIfReady()
{
  if( m_frames.empty() || depthMsecs() < m_targetMsecs )
    return false;
  if( m_hasNextPlay )
    ++m_counters.restarts;
  m_started = true;
  m_hasNextPlay = true;
  m_nextPlay = m_frames.begin()->first;
  m_dryConceals = 0;
  forgetFollowing();
  return true;
}

JitterBuffer::PullResult JitterBuffer::pull()
{
  const qint64 now = m_clock();
  lowerTargetIfDue( now );
  if( !m_started && !startIfReady() )
    return PullResult();

  if( followTarget( now ) )
  {
    // One stretch: a conceal that plays no frame, the buffer a frame deeper.
    ++m_counters.stretched;
    return PullResult{ PullKind::Conceal, QByteArray(), static_cast<quint32>( m_nextPlay ) };
  }
  return playNext();
}

bool JitterBuffer::followTarget( qint64 now )
{
  const int depth = depthMsecs();
  const int frame = m_frameMsecs;
  const bool swing_short = swingIsShort( depth, now );

  const int excess = depth - m_targetMsecs;
  if( !m_draining && excess >= frame )
  {
    if( m_excessSince < 0 )
    {
      m_excessSince = now;
      m_excessLowest = depth;
    }
    m_excessLowest = std::min( m_excessLowest, depth );
    const qint64 held = now - m_excessSince;
    if( ( excess > m_config.dropAboveMsecs && held >= m_config.dropAfterMsecs ) || held >= m_config.lowerAfterMsecs )
    {
      // What the lowest depth since held over the target: a steady stream's
      // whole excess, a batch's trough's -- never a peak's.
      m_draining = true;
      m_drainFrames = std::max( 1, ( m_excessLowest - m_targetMsecs ) / frame );
    }
  }
  else if( !m_draining )
  {
    m_excessSince = -1;
  }

  if( m_draining )
  {
    if( m_drainFrames > 0 && depth - frame >= m_targetMsecs )
    {
      // Played over: the frame at its turn goes, whether it came or not.
      m_frames.erase( m_nextPlay );
      ++m_nextPlay;
      --m_drainFrames;
      ++m_counters.droppedForDelay;
      return false;
    }
    m_draining = false;
    m_drainFrames = 0;
    m_excessSince = -1;
  }

  if( depth > 0 && -excess >= frame )
  {
    if( m_deficitSince < 0 )
      m_deficitSince = now;
    if( now - m_deficitSince >= m_config.lowerAfterMsecs )
    {
      m_deficitSince = -1;
      return true;
    }
  }
  else
  {
    m_deficitSince = -1;
  }
  return swing_short;
}

bool JitterBuffer::swingIsShort( int depth, qint64 now )
{
  if( m_swingSince < 0 )
  {
    m_swingSince = now;
    m_swingLowest = depth;
    m_swingHighest = depth;
    return false;
  }
  m_swingLowest = std::min( m_swingLowest, depth );
  m_swingHighest = std::max( m_swingHighest, depth );
  if( now - m_swingSince < m_config.lowerAfterMsecs )
    return false;
  const int frame = m_frameMsecs;
  const bool batched = m_swingHighest - m_swingLowest > m_targetMsecs + frame;
  const bool short_trough = m_swingLowest <= m_targetMsecs - frame;
  m_swingSince = -1;
  return batched && short_trough;
}

JitterBuffer::PullResult JitterBuffer::playNext()
{
  auto at_turn = m_frames.find( m_nextPlay );
  if( at_turn != m_frames.end() )
  {
    PullResult result{ PullKind::Frame, at_turn->second.payload, static_cast<quint32>( m_nextPlay ) };
    m_frames.erase( at_turn );
    ++m_nextPlay;
    ++m_counters.played;
    m_dryConceals = 0;
    return result;
  }

  if( !m_frames.empty() )
  {
    // Lost, or not here yet with later ones already here: its turn is now.
    const qint64 lowest = m_frames.begin()->first;
    if( lowest - m_nextPlay > m_config.maxConcealFrames )
    {
      ++m_counters.resynced;
      m_nextPlay = lowest;
      return playNext();
    }
    m_dryConceals = 0;
    const qint64 missing = m_nextPlay++;
    auto next = m_frames.find( missing + 1 );
    if( next != m_frames.end() )
    {
      ++m_counters.recovered;
      return PullResult{ PullKind::Recover, next->second.payload, static_cast<quint32>( missing ) };
    }
    ++m_counters.concealed;
    return PullResult{ PullKind::Conceal, QByteArray(), static_cast<quint32>( missing ) };
  }

  // Nothing held at all: the buffer has run dry.
  if( m_dryConceals < m_config.maxConcealFrames )
  {
    ++m_dryConceals;
    ++m_counters.concealed;
    return PullResult{ PullKind::Conceal, QByteArray(), static_cast<quint32>( m_nextPlay++ ) };
  }
  // Fallen silent: the dry conceals gave their turns away for nothing, so
  // they are taken back -- a frame merely held up plays when it comes.
  m_started = false;
  m_nextPlay -= m_dryConceals;
  m_dryConceals = 0;
  forgetFollowing();
  return PullResult();
}
