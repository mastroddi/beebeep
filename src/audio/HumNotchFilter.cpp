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

#include "HumNotchFilter.h"
#include "AudioLog.h"
#include "AudioPipelineFormat.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace
{

constexpr int c_decimation = 16;                                                  // 48 kHz to 3 kHz: the probes need nothing above 70 Hz
constexpr int c_decimatedRate = AudioPipelineFormat::c_sampleRate / c_decimation;
constexpr int c_windowFrames = c_decimatedRate / 2;                               // half a second: 2 Hz apart, a 50 Hz tone clear of 44 and 56
constexpr int c_hopFrames = c_windowFrames / 2;                                   // a window every quarter of a second, each overlapping the last by half
constexpr double c_hopSeconds = static_cast<double>( c_hopFrames ) / c_decimatedRate;
constexpr double c_probeOffsetHz = 6.0;                                           // the neighbours a tone is weighed against, outside its window's main lobe
constexpr std::array<int, 2> c_families = { 50, 60 };
constexpr double c_flushBelow = 1.0e-25;                                          // a state decayed this far is zero: no denormals in a long silence

} // namespace

HumNotchFilter::HumNotchFilter()
 : m_hann( static_cast<size_t>( c_windowFrames ) )
{
  for( int n = 0; n < c_windowFrames; ++n )
  {
    m_hann[ static_cast<size_t>( n ) ] = 0.5 - 0.5 * std::cos( 2.0 * std::numbers::pi * n / ( c_windowFrames - 1 ) );
    m_hannSum += m_hann[ static_cast<size_t>( n ) ];
  }
  m_window.reserve( static_cast<size_t>( c_windowFrames ) );
  m_notches.reserve( static_cast<size_t>( c_maxHarmonicHz / c_families.front() ) + 1 );
}

void HumNotchFilter::process( std::span<float> samples ) noexcept
{
  if( m_notches.empty() )
  {
    listen( samples );
    if( m_notches.empty() )
      return;
  }
  for( float& sample : samples )
  {
    double value = sample;
    for( Notch& notch : m_notches )
    {
      // Transposed direct form II.
      const double out = notch.b0 * value + notch.z1;
      notch.z1 = notch.b1 * value - notch.a1 * out + notch.z2;
      notch.z2 = notch.b2 * value - notch.a2 * out;
      value = out;
    }
    sample = static_cast<float>( value );
  }
  for( Notch& notch : m_notches )
  {
    if( std::abs( notch.z1 ) < c_flushBelow )
      notch.z1 = 0.0;
    if( std::abs( notch.z2 ) < c_flushBelow )
      notch.z2 = 0.0;
  }
}

void HumNotchFilter::rearm() noexcept
{
  m_notches.clear();
  m_mainsHz = 0.0;
  m_decidedAfterMsecs = -1.0;
  m_window.clear();
  m_windowStart = 0;
  m_decimationSum = 0.0;
  m_decimationCount = 0;
  m_heardFrames = 0;
  m_lastTones = {};
}

void HumNotchFilter::listen( std::span<const float> samples ) noexcept
{
  for( float sample : samples )
  {
    ++m_heardFrames;
    // A plain average of 16: its first null at 3 kHz keeps a voice's energy out of the probes' band.
    m_decimationSum += sample;
    if( ++m_decimationCount < c_decimation )
      continue;
    m_window.push_back( static_cast<float>( m_decimationSum / c_decimation ) );
    m_decimationSum = 0.0;
    m_decimationCount = 0;
    if( static_cast<int>( m_window.size() ) < c_windowFrames )
      continue;
    judgeWindow();
    if( !m_notches.empty() )
      return;
    // The second half stays: the next window starts there.
    std::copy( m_window.begin() + c_hopFrames, m_window.end(), m_window.begin() );
    m_window.resize( static_cast<size_t>( c_windowFrames - c_hopFrames ) );
    m_windowStart += c_hopFrames;
  }
}

std::complex<double> HumNotchFilter::probe( double frequency_hz ) const noexcept
{
  // Referred to the absolute time, so a steady tone's phase advances from one window to the next by its offset from frequency_hz.
  const double cycles = frequency_hz / c_decimatedRate;
  std::complex<double> rotation = std::polar( 1.0, -2.0 * std::numbers::pi * std::fmod( cycles * static_cast<double>( m_windowStart ), 1.0 ) );
  const std::complex<double> step = std::polar( 1.0, -2.0 * std::numbers::pi * cycles );
  std::complex<double> sum;
  for( size_t n = 0; n < m_window.size(); ++n )
  {
    sum += static_cast<double>( m_window[ n ] ) * m_hann[ n ] * rotation;
    rotation *= step;
  }
  return sum;
}

void HumNotchFilter::judgeWindow() noexcept
{
  // **Deliberately the fundamental alone**: a voice holds 100 or 120 Hz long enough to look like a harmonic, never 50 or 60.
  std::optional<Tone> found;
  for( int family : c_families )
  {
    const double frequency = family;
    const std::complex<double> tone = probe( frequency );
    const double neighbours = ( std::norm( probe( frequency - c_probeOffsetHz ) ) + std::norm( probe( frequency + c_probeOffsetHz ) ) ) / 2.0;
    const double ratio_db = 10.0 * std::log10( std::norm( tone ) / std::max( neighbours, 1.0e-30 ) );
    const double level_dbfs = 20.0 * std::log10( std::max( 2.0 * std::abs( tone ) / m_hannSum, 1.0e-12 ) );
    if( ratio_db >= c_tonalRatioDb && level_dbfs >= c_floorDbfs )
    {
      found = Tone{ family, tone };
      break;
    }
  }
  std::rotate( m_lastTones.begin(), m_lastTones.begin() + 1, m_lastTones.end() );
  m_lastTones.back() = found;
  const auto& [ first, second, third ] = m_lastTones;
  if( !first || !second || !third || first->family != third->family || second->family != third->family )
    return;
  // A steady tone off the probe by d hertz turns by 2 pi d a second: two advances in a row that agree are the mains, a voice drifts.
  const double offset_one = std::arg( second->value / first->value ) / ( 2.0 * std::numbers::pi * c_hopSeconds );
  const double offset_two = std::arg( third->value / second->value ) / ( 2.0 * std::numbers::pi * c_hopSeconds );
  const double offset = ( offset_one + offset_two ) / 2.0;
  if( std::abs( offset_one - offset_two ) > c_agreeHz || std::abs( offset ) > c_maxOffsetHz )
    return;
  decide( third->family + offset );
}

void HumNotchFilter::decide( double mains_hz ) noexcept
{
  m_mainsHz = mains_hz;
  m_decidedAfterMsecs = AudioPipelineFormat::msecsOf( m_heardFrames );
  // The same Q for every harmonic: each notch k times as wide as the first, as a drift moves the k-th harmonic k times as far.
  const double q = mains_hz / c_widthPerHarmonicHz;
  for( int harmonic = 1; harmonic * mains_hz <= c_maxHarmonicHz + c_maxOffsetHz * harmonic; ++harmonic )
  {
    const double omega = 2.0 * std::numbers::pi * harmonic * mains_hz / AudioPipelineFormat::c_sampleRate;
    const double alpha = std::sin( omega ) / ( 2.0 * q );
    const double a0 = 1.0 + alpha;
    Notch notch;
    notch.b0 = 1.0 / a0;
    notch.b1 = -2.0 * std::cos( omega ) / a0;
    notch.b2 = notch.b0;
    notch.a1 = notch.b1;
    notch.a2 = ( 1.0 - alpha ) / a0;
    m_notches.push_back( notch );
  }
  qCInfo( lcAudio ) << "HumNotchFilter: a mains hum at" << qPrintable( QString::number( mains_hz, 'f', 3 ) ) << "Hz after" << qRound( m_decidedAfterMsecs )
                    << "ms of the microphone:" << m_notches.size() << "notches on";
}
