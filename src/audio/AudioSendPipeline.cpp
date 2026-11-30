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

#include "AudioSendPipeline.h"
#include "AudioFrameChannelInterface.h"
#include "AudioMediaFrame.h"
#include "AudioPipelineFormat.h"
#include "AudioProcessorInterface.h"

#include <algorithm>

AudioSendPipeline::AudioSendPipeline( const OpusEncoderConfig& config, AudioProcessorInterface* processor, AudioFrameChannelInterface* channel )
 : m_encoder( config ),
   mp_processor( processor ),
   mp_channel( channel )
{
  m_chunk.reserve( AudioPipelineFormat::c_chunkFrames );
  m_frame.reserve( static_cast<size_t>( m_encoder.frameSamples() ) );
}

void AudioSendPipeline::pushCaptured( std::span<const float> samples )
{
  while( !samples.empty() )
  {
    const size_t room = AudioPipelineFormat::c_chunkFrames - m_chunk.size();
    const size_t taken = std::min( room, samples.size() );
    m_chunk.insert( m_chunk.end(), samples.begin(), samples.begin() + static_cast<long long>( taken ) );
    samples = samples.subspan( taken );
    if( m_chunk.size() == AudioPipelineFormat::c_chunkFrames )
      processChunk();
  }
}

void AudioSendPipeline::processChunk()
{
  if( mp_processor )
    mp_processor->processCapture( m_chunk );
  m_captureLevel.addSamples( m_chunk );
  if( m_muted || m_onHold )
    std::fill( m_chunk.begin(), m_chunk.end(), 0.0f );
  m_frame.insert( m_frame.end(), m_chunk.begin(), m_chunk.end() );
  m_chunk.clear();
  if( static_cast<int>( m_frame.size() ) >= m_encoder.frameSamples() )
    sendFrame();
  // A frame boundary: the new duration starts here, never in the middle of a frame.
  if( m_pendingFrameMsecs > 0 && m_frame.empty() )
  {
    m_encoder.setFrameMsecs( m_pendingFrameMsecs );
    m_pendingFrameMsecs = 0;
  }
}

void AudioSendPipeline::sendFrame()
{
  const QByteArray packet = m_encoder.encode( m_frame );
  m_frame.clear();
  if( packet.isEmpty() || !mp_channel )
    return;
  quint8 flags = 0;
  if( m_muted )
    flags |= AudioMediaFrame::c_flagMuted;
  if( m_onHold )
    flags |= AudioMediaFrame::c_flagOnHold;
  mp_channel->sendFrame( AudioMediaFrame( flags, packet ).toByteArray() );
  ++m_framesSent;
  m_packetBytesSent += packet.size();
}

void AudioSendPipeline::setFrameMsecs( int frame_msecs )
{
  OpusEncoderConfig config = m_encoder.config();
  config.frameMsecs = frame_msecs;
  const int rounded = config.clamped().frameMsecs;
  m_pendingFrameMsecs = 0;
  if( rounded == m_encoder.config().frameMsecs )
    return;
  if( m_frame.empty() )
    m_encoder.setFrameMsecs( rounded );
  else
    m_pendingFrameMsecs = rounded;
}

void AudioSendPipeline::setEncoderTargets( int bitrate_bps, int loss_percent )
{
  m_encoder.setBitrateBps( bitrate_bps );
  m_encoder.setExpectedLossPercent( loss_percent );
}
