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

#include "SyntheticEchoPath.h"
#include "AudioPipelineFormat.h"

#include <cmath>
#include <numbers>

namespace
{

float amplitudeOf( int dbfs )
{
  return dbfs <= SyntheticEchoPath::c_offDbfs ? 0.0f : static_cast<float>( std::pow( 10.0, dbfs / 20.0 ) );
}

// A USB headset's mains hum as measured once: 50 Hz and its harmonics, each below the fundamental by these decibels.
constexpr double c_humHarmonics[][2] = { { 50.0, 0.0 }, { 100.0, -6.0 }, { 150.0, -10.0 }, { 250.0, -14.0 } };

} // namespace

SyntheticEchoPath::SyntheticEchoPath( int delay_msecs, int gain_db, int hum_dbfs, int noise_dbfs )
 : m_delayMsecs( std::max( 0, delay_msecs ) ),
   m_gain( delay_msecs > 0 ? static_cast<float>( std::pow( 10.0, gain_db / 20.0 ) ) : 0.0f ),
   m_humAmplitude( amplitudeOf( hum_dbfs ) ),
   // Uniform noise of this RMS: its peak is sqrt(3) times it.
   m_noiseAmplitude( amplitudeOf( noise_dbfs ) * std::numbers::sqrt3_v<float> ),
   m_history( static_cast<size_t>( AudioPipelineFormat::framesFor( c_historyMsecs ) ), 0.0f ),
   m_historyAt( m_history.size(), -1 )
{
  for( size_t h = 0; h < m_humGains.size(); ++h )
    m_humGains[ h ] = m_humAmplitude * static_cast<float>( std::pow( 10.0, c_humHarmonics[ h ][ 1 ] / 20.0 ) );
}

qint64 SyntheticEchoPath::sampleIndex( double msecs ) noexcept
{
  return std::llround( msecs * AudioPipelineFormat::c_framesPerMsec );
}

void SyntheticEchoPath::played( double start_msecs, std::span<const float> samples )
{
  const std::lock_guard lock( m_mutex );
  const qint64 first = sampleIndex( start_msecs );
  const auto size = static_cast<qint64>( m_history.size() );
  for( size_t i = 0; i < samples.size(); ++i )
  {
    const qint64 index = first + static_cast<qint64>( i );
    const auto slot = static_cast<size_t>( index % size );
    m_history[ slot ] = samples[ i ];
    m_historyAt[ slot ] = index;
  }
}

void SyntheticEchoPath::addTo( double start_msecs, std::span<float> samples )
{
  const std::lock_guard lock( m_mutex );
  const qint64 first = sampleIndex( start_msecs );
  const qint64 echo_first = first - sampleIndex( m_delayMsecs );
  const auto size = static_cast<qint64>( m_history.size() );
  std::uniform_real_distribution<float> noise( -1.0f, 1.0f );
  for( size_t i = 0; i < samples.size(); ++i )
  {
    float added = 0.0f;
    const qint64 echo_index = echo_first + static_cast<qint64>( i );
    if( m_gain > 0.0f && echo_index >= 0 )
    {
      const auto slot = static_cast<size_t>( echo_index % size );
      if( m_historyAt[ slot ] == echo_index )
        added += m_gain * m_history[ slot ];
    }
    if( m_humAmplitude > 0.0f )
    {
      // By the sample's own index: the hum's phase runs on whatever the chunks.
      const double seconds = static_cast<double>( first + static_cast<qint64>( i ) ) / AudioPipelineFormat::c_sampleRate;
      for( size_t h = 0; h < m_humGains.size(); ++h )
        added += m_humGains[ h ] * static_cast<float>( std::sin( 2.0 * std::numbers::pi * c_humHarmonics[ h ][ 0 ] * seconds ) );
    }
    if( m_noiseAmplitude > 0.0f )
      added += m_noiseAmplitude * noise( m_random );
    samples[ i ] += added;
  }
}
