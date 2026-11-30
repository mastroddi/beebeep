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

#include "AudioPullDevice.h"
#include "AudioPipelineFormat.h"
#include "AudioSampleConverter.h"

#include <algorithm>

AudioPullDevice::AudioPullDevice( const QAudioFormat& format, AudioPlaybackBackendInterface::SamplesFiller filler, QObject* parent )
 : QIODevice( parent ),
   m_format( format ),
   m_filler( std::move( filler ) ),
   m_resampler( AudioPipelineFormat::c_sampleRate, format.sampleRate() )
{
  setObjectName( QStringLiteral( "AudioPullDevice" ) );
}

bool AudioPullDevice::open( OpenMode mode )
{
  return QIODevice::open( mode | QIODevice::Unbuffered );
}

bool AudioPullDevice::isSequential() const
{
  return true;
}

qint64 AudioPullDevice::bytesAvailable() const
{
  // Always as much as asked for: the filler never runs out.
  return m_format.bytesForDuration( 1000000 ) + QIODevice::bytesAvailable();
}

qint64 AudioPullDevice::readData( char* data, qint64 max_size )
{
  const int bytes_per_frame = m_format.bytesPerFrame();
  if( bytes_per_frame <= 0 || !m_filler )
    return 0;
  const size_t frames = static_cast<size_t>( max_size / bytes_per_frame );
  // One read is one pull of the device: the filler is asked once for the whole batch (what this rate needs, rounded up, and
  // a remainder kept for the next read), so whoever fills sees the device's real pattern of requests.
  while( m_deviceSamples.size() < frames )
  {
    const size_t missing = frames - m_deviceSamples.size();
    const size_t wanted = ( missing * static_cast<size_t>( AudioPipelineFormat::c_sampleRate ) + static_cast<size_t>( m_format.sampleRate() ) - 1 )
                            / static_cast<size_t>( m_format.sampleRate() );
    m_pipelineSamples.assign( std::max<size_t>( wanted, 1 ), 0.0f );
    m_filler( m_pipelineSamples );
    m_resampler.process( m_pipelineSamples, m_deviceSamples );
  }
  AudioSampleConverter::fromMonoFloat( std::span<const float>( m_deviceSamples.data(), frames ), m_format, data );
  m_deviceSamples.erase( m_deviceSamples.begin(), m_deviceSamples.begin() + static_cast<long long>( frames ) );
  return static_cast<qint64>( frames ) * bytes_per_frame;
}

qint64 AudioPullDevice::writeData( const char*, qint64 )
{
  return -1;
}
