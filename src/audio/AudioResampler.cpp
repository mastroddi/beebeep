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

#include "AudioResampler.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <numeric>

namespace
{

/** @brief The zeroth-order modified Bessel function of the first kind, by its series: the Kaiser window's kernel. */
double besselI0( double x )
{
  double sum = 1.0;
  double term = 1.0;
  const double half_x = x / 2.0;
  for( int k = 1; k < 50; ++k )
  {
    term *= ( half_x / k ) * ( half_x / k );
    sum += term;
    if( term < sum * 1.0e-12 )
      break;
  }
  return sum;
}

} // namespace

AudioResampler::AudioResampler( int input_rate, int output_rate )
 : m_inputRate( std::max( 1, input_rate ) ),
   m_outputRate( std::max( 1, output_rate ) )
{
  const int divisor = std::gcd( m_inputRate, m_outputRate );
  m_upFactor = m_outputRate / divisor;
  m_downFactor = m_inputRate / divisor;
  if( !isPassThrough() )
    designFilter();
  reset();
}

void AudioResampler::designFilter()
{
  // The prototype low-pass runs at the upsampled rate (input * up): its
  // cut-off is the lower Nyquist frequency there, a fraction below it.
  const int length = c_tapsPerPhase * m_upFactor;
  const double cutoff = c_cutoffFraction * 0.5 / std::max( m_upFactor, m_downFactor ); // cycles per upsampled sample
  const double centre = ( length - 1 ) / 2.0;
  const double window_norm = besselI0( c_kaiserBeta );
  m_coefficients.assign( static_cast<size_t>( length ), 0.0f );
  for( int i = 0; i < length; ++i )
  {
    const double t = i - centre;
    const double sinc = t == 0.0 ? 2.0 * cutoff : std::sin( 2.0 * std::numbers::pi * cutoff * t ) / ( std::numbers::pi * t );
    const double ratio = t / centre;
    const double window = besselI0( c_kaiserBeta * std::sqrt( std::max( 0.0, 1.0 - ratio * ratio ) ) ) / window_norm;
    // Times up: the zeros the upsampling inserts take that much energy away.
    m_coefficients[static_cast<size_t>( i )] = static_cast<float>( sinc * window * m_upFactor );
  }
}

double AudioResampler::latencyInputFrames() const noexcept
{
  if( isPassThrough() )
    return 0.0;
  return ( c_tapsPerPhase * m_upFactor - 1 ) / 2.0 / m_upFactor;
}

void AudioResampler::process( std::span<const float> input, std::vector<float>& output )
{
  if( isPassThrough() )
  {
    output.insert( output.end(), input.begin(), input.end() );
    return;
  }

  // m_buffer holds the last c_tapsPerPhase - 1 input samples, then input.
  // m_position counts upsampled samples from the first new input sample.
  const size_t history = static_cast<size_t>( c_tapsPerPhase - 1 );
  m_buffer.resize( history );
  m_buffer.insert( m_buffer.end(), input.begin(), input.end() );
  const long long input_count = static_cast<long long>( input.size() );
  const long long up = m_upFactor;

  while( m_position / up < input_count )
  {
    const long long newest = m_position / up;
    const long long phase = m_position % up;
    const float* coefficient = m_coefficients.data() + phase;
    const float* sample = m_buffer.data() + history + newest;
    float sum = 0.0f;
    for( int k = 0; k < c_tapsPerPhase; ++k )
    {
      sum += *coefficient * *sample;
      coefficient += up;
      --sample;
    }
    output.push_back( sum );
    m_position += m_downFactor;
  }
  m_position -= input_count * up;

  m_buffer.erase( m_buffer.begin(), m_buffer.end() - static_cast<long long>( history ) );
}

void AudioResampler::reset()
{
  m_buffer.assign( static_cast<size_t>( c_tapsPerPhase - 1 ), 0.0f );
  m_position = 0;
}
