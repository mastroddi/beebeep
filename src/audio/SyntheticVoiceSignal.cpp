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

#include "SyntheticVoiceSignal.h"
#include "AudioPipelineFormat.h"
#include "ChirpMark.h"

#include <algorithm>
#include <cmath>

SyntheticVoiceSignal::SyntheticVoiceSignal( int mark_interval_msecs, float noise_dbfs, float mark_dbfs, quint32 seed )
 : m_markInterval( AudioPipelineFormat::framesFor( std::max( mark_interval_msecs, 2 * ChirpMark::c_durationMsecs ) ) ),
   m_noiseAmplitude( std::pow( 10.0f, noise_dbfs / 20.0f ) ),
   m_mark( ChirpMark::samples( std::pow( 10.0f, mark_dbfs / 20.0f ) ) ),
   m_random( seed ),
   m_white( -1.0f, 1.0f ),
   m_talkRandom( seed + 1 ),
   m_nextMark( m_markInterval / 2 )
{
}

void SyntheticVoiceSignal::setTalk( float talk_dbfs )
{
  m_talkAmplitude = talk_dbfs <= -120.0f ? 0.0f : std::pow( 10.0f, talk_dbfs / 20.0f );
}

void SyntheticVoiceSignal::setTurns( int turn, int turn_msecs, int overlap_msecs, qint64 position_zero_frame )
{
  m_turn = turn == 1 || turn == 2 ? turn : 0;
  m_turnFrames = AudioPipelineFormat::framesFor( std::max( 1, turn_msecs ) );
  m_overlapFrames = std::clamp<qint64>( AudioPipelineFormat::framesFor( std::max( 0, overlap_msecs ) ), 0, m_turnFrames );
  m_positionZeroFrame = position_zero_frame;
}

bool SyntheticVoiceSignal::isMyTurn() const noexcept
{
  if( m_turn == 0 )
    return true;
  const qint64 pair = 2 * m_turnFrames;
  // Into the pair of turns on the shared clock, shifted so that this voice's own turn starts at 0.
  qint64 into = ( m_positionZeroFrame + m_position - ( m_turn == 2 ? m_turnFrames : 0 ) ) % pair;
  if( into < 0 )
    into += pair;
  return into < m_turnFrames + m_overlapFrames;
}

float SyntheticVoiceSignal::nextPinkNoise()
{
  // Paul Kellet's refined filter: white noise to a -3 dB per octave slope.
  const float white = m_white( m_random );
  m_pink[0] = 0.99886f * m_pink[0] + white * 0.0555179f;
  m_pink[1] = 0.99332f * m_pink[1] + white * 0.0750759f;
  m_pink[2] = 0.96900f * m_pink[2] + white * 0.1538520f;
  m_pink[3] = 0.86650f * m_pink[3] + white * 0.3104856f;
  m_pink[4] = 0.55000f * m_pink[4] + white * 0.5329522f;
  m_pink[5] = -0.7616f * m_pink[5] - white * 0.0168980f;
  const float pink = m_pink[0] + m_pink[1] + m_pink[2] + m_pink[3] + m_pink[4] + m_pink[5] + m_pink[6] + white * 0.5362f;
  m_pink[6] = white * 0.115926f;
  return pink * 0.11f; // about unit peak
}

void SyntheticVoiceSignal::generate( std::span<float> out )
{
  const qint64 mark_length = static_cast<qint64>( m_mark.size() );
  for( float& sample : out )
  {
    if( m_position == m_nextMark )
      m_markStarts.append( m_position );
    float amplitude = m_noiseAmplitude;
    if( m_talkAmplitude > 0.0f )
    {
      if( m_talkLeft-- <= 0 )
      {
        m_talking = !m_talking;
        const auto span_msecs = static_cast<int>( m_talking ? 120 + m_talkRandom() % 281 : 80 + m_talkRandom() % 221 );
        m_talkLeft = AudioPipelineFormat::framesFor( span_msecs );
        m_talkLevel = 0.3f + static_cast<float>( m_talkRandom() % 71 ) / 100.0f;
      }
      if( m_talking && isMyTurn() )
        amplitude += m_talkAmplitude * m_talkLevel;
    }
    float value = amplitude * nextPinkNoise();
    const qint64 into_mark = m_position - ( m_markStarts.isEmpty() ? -mark_length : m_markStarts.last() );
    if( into_mark >= 0 && into_mark < mark_length )
      value += m_mark[static_cast<size_t>( into_mark )];
    if( m_position == m_nextMark )
      m_nextMark += m_markInterval;
    sample = value;
    ++m_position;
  }
}
