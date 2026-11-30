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

#include "ChirpMark.h"
#include "AudioPipelineFormat.h"

#include <cmath>
#include <numbers>

int ChirpMark::frameCount() noexcept
{
  return AudioPipelineFormat::framesFor( c_durationMsecs );
}

std::vector<float> ChirpMark::samples( float amplitude )
{
  const int count = frameCount();
  const double rate = AudioPipelineFormat::c_sampleRate;
  const double duration = count / rate;
  const double sweep = ( c_endHz - c_startHz ) / duration;
  const int fade = static_cast<int>( c_fadeMsecs * rate / 1000.0 );
  std::vector<float> mark( static_cast<size_t>( count ) );
  for( int i = 0; i < count; ++i )
  {
    const double t = i / rate;
    const double phase = 2.0 * std::numbers::pi * ( c_startHz * t + sweep * t * t / 2.0 );
    double envelope = 1.0;
    if( i < fade )
      envelope = 0.5 - 0.5 * std::cos( std::numbers::pi * i / fade );
    else if( i >= count - fade )
      envelope = 0.5 - 0.5 * std::cos( std::numbers::pi * ( count - 1 - i ) / fade );
    mark[static_cast<size_t>( i )] = static_cast<float>( amplitude * envelope * std::sin( phase ) );
  }
  return mark;
}
