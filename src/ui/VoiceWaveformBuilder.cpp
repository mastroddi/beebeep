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

#include "VoiceWaveformBuilder.h"

#include <algorithm>
#include <cmath>

namespace
{
constexpr int c_frameDurationMs = 20;
}

VoiceWaveformBuilder::VoiceWaveformBuilder( int bar_count )
  : m_barCount( std::max( bar_count, 1 ) )
{
}

void VoiceWaveformBuilder::addSamples( std::span<const float> mono_samples, int sample_rate )
{
  if( sample_rate <= 0 )
    return;

  if( sample_rate != m_sampleRate )
  {
    m_sampleRate = sample_rate;
    m_pendingSquareSum = 0.0;
    m_pendingSampleCount = 0;
  }

  const int samples_per_frame = std::max( m_sampleRate * c_frameDurationMs / 1000, 1 );

  for( const float sample : mono_samples )
  {
    m_pendingSquareSum += static_cast<double>( sample ) * sample;
    if( ++m_pendingSampleCount == samples_per_frame )
    {
      m_frameRms.append( static_cast<float>( std::sqrt( m_pendingSquareSum / samples_per_frame ) ) );
      m_pendingSquareSum = 0.0;
      m_pendingSampleCount = 0;
    }
  }
}

QByteArray VoiceWaveformBuilder::build() const
{
  QList<float> frames = m_frameRms;
  if( m_pendingSampleCount > 0 )
    frames.append( static_cast<float>( std::sqrt( m_pendingSquareSum / m_pendingSampleCount ) ) );

  if( frames.isEmpty() )
    return QByteArray();

  const int bar_count = std::min( m_barCount, static_cast<int>( frames.size() ) );
  QList<float> bar_rms( bar_count, 0.0f );
  for( int bar = 0; bar < bar_count; ++bar )
  {
    const qsizetype first_frame = frames.size() * bar / bar_count;
    const qsizetype end_frame = frames.size() * ( bar + 1 ) / bar_count;
    bar_rms[ bar ] = *std::max_element( frames.cbegin() + first_frame, frames.cbegin() + end_frame );
  }

  QByteArray bars( bar_count, '\0' );
  const float peak_rms = *std::max_element( bar_rms.cbegin(), bar_rms.cend() );
  if( peak_rms < c_silenceFloor )
    return bars;

  for( int bar = 0; bar < bar_count; ++bar )
  {
    if( bar_rms.at( bar ) <= 0.0f )
      continue;

    const float db_below_peak = 20.0f * std::log10( bar_rms.at( bar ) / peak_rms );
    const float level = std::clamp( 1.0f + db_below_peak / c_dynamicRangeDb, 0.0f, 1.0f );
    bars[ bar ] = static_cast<char>( static_cast<quint8>( std::lround( level * 255.0f ) ) );
  }

  return bars;
}
