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

#include "ChirpMarkDetector.h"
#include "ChirpMark.h"

#include <cmath>

namespace
{

/** @brief Positions correlated per step: one in two, a precision of 1/24 ms at 48 kHz. */
constexpr qint64 c_stride = 2;

} // namespace

ChirpMarkDetector::ChirpMarkDetector( double threshold, float gate_dbfs )
 : m_threshold( threshold ),
   m_template( ChirpMark::samples( 1.0f ) )
{
  const double gate = std::pow( 10.0, gate_dbfs / 20.0 );
  m_gateEnergy = gate * gate * static_cast<double>( m_template.size() );
  double energy = 0.0;
  for( float sample : m_template )
    energy += static_cast<double>( sample ) * sample;
  m_templateNorm = std::sqrt( energy );
}

double ChirpMarkDetector::correlationAt( size_t offset ) const
{
  double product = 0.0;
  double energy = 0.0;
  const float* window = m_history.data() + offset;
  for( size_t i = 0; i < m_template.size(); ++i )
  {
    product += static_cast<double>( window[i] ) * m_template[i];
    energy += static_cast<double>( window[i] ) * window[i];
  }
  if( energy < m_gateEnergy )
    return 0.0;
  return product / ( std::sqrt( energy ) * m_templateNorm );
}

QList<qint64> ChirpMarkDetector::feed( std::span<const float> samples )
{
  QList<qint64> found;
  m_history.insert( m_history.end(), samples.begin(), samples.end() );
  const qint64 length = static_cast<qint64>( m_template.size() );
  const qint64 end = m_historyStart + static_cast<qint64>( m_history.size() );

  for( ; m_nextPosition + length <= end; m_nextPosition += c_stride )
  {
    const size_t offset = static_cast<size_t>( m_nextPosition - m_historyStart );
    double value = 0.0;
    if( m_nextPosition >= m_quietUntil )
    {
      // A cheap look first: the window's energy from one sample in eight,
      // so a quiet window costs no correlation.
      double energy = 0.0;
      for( qint64 i = 0; i < length; i += 8 )
        energy += static_cast<double>( m_history[offset + static_cast<size_t>( i )] ) * m_history[offset + static_cast<size_t>( i )];
      if( energy * 8.0 >= m_gateEnergy )
        value = correlationAt( offset );
    }
    if( value >= m_threshold )
    {
      if( !m_inPeak || value > m_peakValue )
      {
        m_peakValue = value;
        m_peakPosition = m_nextPosition;
      }
      m_inPeak = true;
    }
    if( m_inPeak && m_nextPosition - m_peakPosition > length / 2 )
    {
      m_detections.append( m_peakPosition );
      m_correlations.append( m_peakValue );
      found.append( m_peakPosition );
      m_inPeak = false;
      m_quietUntil = m_peakPosition + 2 * length;
    }
  }

  // Keep what the next windows still need.
  const qint64 keep_from = std::min( m_nextPosition, end );
  if( keep_from > m_historyStart )
  {
    m_history.erase( m_history.begin(), m_history.begin() + static_cast<long long>( keep_from - m_historyStart ) );
    m_historyStart = keep_from;
  }
  return found;
}
