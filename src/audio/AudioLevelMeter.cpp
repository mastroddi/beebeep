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

#include "AudioLevelMeter.h"

#include <algorithm>
#include <cmath>

void AudioLevelMeter::addSamples( std::span<const float> samples ) noexcept
{
  m_rms = rmsOf( samples );
  m_rmsDbfs = toDbfs( m_rms );
  m_peakDbfs = toDbfs( peakOf( samples ) );
  m_smoothedDbfs = std::max( m_rmsDbfs, m_smoothedDbfs - c_releaseDbPerBlock );
}

float AudioLevelMeter::level() const noexcept
{
  return std::clamp( ( m_smoothedDbfs - c_floorDbfs ) / -c_floorDbfs, 0.0f, 1.0f );
}

void AudioLevelMeter::reset() noexcept
{
  m_rms = 0.0f;
  m_rmsDbfs = c_floorDbfs;
  m_peakDbfs = c_floorDbfs;
  m_smoothedDbfs = c_floorDbfs;
}

float AudioLevelMeter::rmsOf( std::span<const float> samples ) noexcept
{
  if( samples.empty() )
    return 0.0f;
  double sum = 0.0;
  for( float sample : samples )
    sum += static_cast<double>( sample ) * sample;
  return static_cast<float>( std::sqrt( sum / static_cast<double>( samples.size() ) ) );
}

float AudioLevelMeter::peakOf( std::span<const float> samples ) noexcept
{
  float peak = 0.0f;
  for( float sample : samples )
    peak = std::max( peak, std::fabs( sample ) );
  return peak;
}

float AudioLevelMeter::toDbfs( float amplitude ) noexcept
{
  if( amplitude <= 0.0f )
    return c_floorDbfs;
  return std::max( c_floorDbfs, 20.0f * std::log10( amplitude ) );
}
