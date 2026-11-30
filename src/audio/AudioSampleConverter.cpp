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

#include "AudioSampleConverter.h"

#include <algorithm>
#include <cmath>
#include <cstring>

void AudioSampleConverter::toMonoFloat( const char* bytes, qsizetype byte_count, const QAudioFormat& format, std::vector<float>& output )
{
  const int bytes_per_frame = format.bytesPerFrame();
  const int bytes_per_sample = format.bytesPerSample();
  const int channels = format.channelCount();
  if( bytes_per_frame <= 0 || channels <= 0 )
    return;
  const qsizetype frames = byte_count / bytes_per_frame;
  output.reserve( output.size() + static_cast<size_t>( frames ) );
  for( qsizetype frame = 0; frame < frames; ++frame )
  {
    const char* frame_start = bytes + frame * bytes_per_frame;
    float sum = 0.0f;
    for( int channel = 0; channel < channels; ++channel )
      sum += format.normalizedSampleValue( frame_start + channel * bytes_per_sample );
    output.push_back( sum / static_cast<float>( channels ) );
  }
}

void AudioSampleConverter::fromMonoFloat( std::span<const float> samples, const QAudioFormat& format, char* out )
{
  const int channels = format.channelCount();
  for( float sample : samples )
  {
    const float clamped = std::clamp( sample, -1.0f, 1.0f );
    for( int channel = 0; channel < channels; ++channel )
    {
      switch( format.sampleFormat() )
      {
      case QAudioFormat::UInt8:
      {
        const quint8 value = static_cast<quint8>( std::lround( ( clamped + 1.0f ) * 127.5f ) );
        std::memcpy( out, &value, sizeof( value ) );
        out += sizeof( value );
        break;
      }
      case QAudioFormat::Int16:
      {
        const qint16 value = static_cast<qint16>( std::lround( clamped * 32767.0f ) );
        std::memcpy( out, &value, sizeof( value ) );
        out += sizeof( value );
        break;
      }
      case QAudioFormat::Int32:
      {
        const qint32 value = static_cast<qint32>( std::llround( static_cast<double>( clamped ) * 2147483647.0 ) );
        std::memcpy( out, &value, sizeof( value ) );
        out += sizeof( value );
        break;
      }
      case QAudioFormat::Float:
        std::memcpy( out, &clamped, sizeof( clamped ) );
        out += sizeof( clamped );
        break;
      default:
        break;
      }
    }
  }
}
