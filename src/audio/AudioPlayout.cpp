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

#include "AudioPlayout.h"
#include "AudioPipelineFormat.h"
#include "PlayoutClock.h"

#include <algorithm>

AudioPlayout::AudioPlayout( const AudioPlayoutConfig& config, bool paced, AudioPreciseClock clock )
 : m_config( config.clamped() ),
   m_clock( std::move( clock ) ),
   m_tickFrames( AudioPipelineFormat::framesFor( m_config.tickMsecs ) ),
   mp_tick( std::make_unique<PlayoutClock>( m_config.tickMsecs, paced, m_clock ) ),
   m_ring( static_cast<size_t>( AudioPipelineFormat::framesFor( m_config.ringMsecs ) ) ),
   m_pulls( c_pullRecords ),
   m_fill( m_tickFrames, AudioPipelineFormat::framesFor( m_config.marginMsecs ), m_config.windowMsecs ),
   m_tickSamples( static_cast<size_t>( m_tickFrames ) )
{
}

AudioPlayout::~AudioPlayout()
{
  stop();
}

void AudioPlayout::start( Source source )
{
  m_source = std::move( source );
  mp_tick->start( [this]() { onTick(); } );
}

void AudioPlayout::stop()
{
  mp_tick->stop();
  m_source = nullptr;
}

AudioPlaybackBackendInterface::SamplesFiller AudioPlayout::deviceFiller()
{
  m_primed = false;
  m_fill.newDevice();
  m_pulledFrames = 0;
  m_largestPullFrames = 0;
  m_lastPullMsecs = -1.0;
  return [this]( std::span<float> samples ) { consume( samples ); };
}

void AudioPlayout::pump()
{
  mp_tick->pump();
}

double AudioPlayout::lowestMarginMsecs() const noexcept
{
  return AudioPipelineFormat::msecsOf( m_fill.lowestMarginFrames() );
}

int AudioPlayout::tickResyncs() const noexcept
{
  return mp_tick->resyncs();
}

void AudioPlayout::consume( std::span<float> out )
{
  const size_t fill_before = m_ring.available();
  const size_t got = m_ring.read( out );
  std::fill( out.begin() + static_cast<std::ptrdiff_t>( got ), out.end(), 0.0f );
  DevicePull pull;
  pull.atMsecs = m_clock();
  pull.frames = static_cast<int>( out.size() );
  pull.fillBefore = static_cast<int>( fill_before );
  pull.whole = got == out.size();
  // Full only if the tick has not run for hundreds of pulls: then nobody reads the figures either.
  (void)m_pulls.write( std::span<const DevicePull>( &pull, 1 ) );
}

void AudioPlayout::onTick()
{
  DevicePull pull;
  bool served_whole = false;
  while( m_pulls.read( std::span<DevicePull>( &pull, 1 ) ) == 1 )
  {
    if( m_lastPullMsecs >= 0.0 )
      noteSample( m_pullMsecs, pull.atMsecs - m_lastPullMsecs );
    m_lastPullMsecs = pull.atMsecs;
    noteSample( m_pullFrames, static_cast<double>( pull.frames ) );
    m_pulledFrames += pull.frames;
    m_largestPullFrames = std::max( m_largestPullFrames, pull.frames );
    if( !pull.whole && m_primed )
      ++m_underruns;
    served_whole = served_whole || pull.whole;
    m_fill.notePull( pull.atMsecs, pull.frames, pull.fillBefore );
    if( m_pullObserver )
      m_pullObserver( pull.atMsecs, pull.frames );
  }
  m_primed = m_primed || served_whole;
  const size_t fill = m_ring.available();
  noteSample( m_ringFillMsecs, AudioPipelineFormat::msecsOf( static_cast<qint64>( fill ) ) );
  const int ticks = m_fill.ticksToWrite( m_clock(), static_cast<int>( m_ring.capacity() - fill ) );
  for( int tick = 0; tick < ticks && m_source; ++tick )
  {
    std::fill( m_tickSamples.begin(), m_tickSamples.end(), 0.0f );
    m_source( m_tickSamples );
    (void)m_ring.write( m_tickSamples );
  }
}

void AudioPlayout::noteSample( QList<double>& samples, double value )
{
  samples.append( value );
  if( samples.size() > c_maxSamples )
    samples.removeFirst();
}
