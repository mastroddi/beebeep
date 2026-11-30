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

#include "AudioReceivePipeline.h"
#include "AudioCodecDuration.h"
#include "AudioMediaFrame.h"
#include "AudioPipelineFormat.h"
#include "AudioProcessorInterface.h"

#include <algorithm>

AudioReceivePipeline::AudioReceivePipeline( const JitterBufferConfig& jitter, int decoder_complexity, AudioProcessorInterface* processor,
                                            AudioClock clock )
 : m_jitterBuffer( jitter, std::move( clock ) ),
   m_decoder( decoder_complexity ),
   mp_processor( processor ),
   m_frameSamples( AudioPipelineFormat::framesFor( m_jitterBuffer.config().frameMsecs ) )
{
}

namespace
{
/** The frame's duration in whole ms, rounded up (2.5 ms is 3): 0 when its codec or packet does not say. */
int durationMsecsOf( const QByteArray& frame )
{
  const AudioMediaFrame media = AudioMediaFrame::fromByteArray( frame );
  const int samples = media.format() == AudioMediaFrame::c_format ? AudioCodecDuration::samplesOf( media.codecValue(), media.packet() ) : 0;
  return ( samples + AudioPipelineFormat::c_framesPerMsec - 1 ) / AudioPipelineFormat::c_framesPerMsec;
}
} // anonymous namespace

void AudioReceivePipeline::receiveFrame( quint32 sequence, qint64 sender_msecs, const QByteArray& frame )
{
  m_jitterBuffer.insert( sequence, sender_msecs, frame, m_jitterBuffer.now(), durationMsecsOf( frame ) );
}

void AudioReceivePipeline::receiveFrame( quint32 sequence, qint64 sender_msecs, const QByteArray& frame, qint64 arrival_msecs )
{
  m_jitterBuffer.insert( sequence, sender_msecs, frame, arrival_msecs, durationMsecsOf( frame ) );
}

void AudioReceivePipeline::fill( std::span<float> out )
{
  while( !out.empty() )
  {
    if( m_decodedRead >= m_decoded.size() )
    {
      m_decoded.clear();
      m_decodedRead = 0;
      m_renderedUpTo = 0;
      produceFramePeriod();
    }
    const size_t taken = std::min( out.size(), m_decoded.size() - m_decodedRead );
    // **Deliberately at the hand-out, not at the decode**: the canceller's reference is each chunk when the playout
    // takes it for the speaker, not the second half of a 20 ms frame 10 ms early.
    constexpr size_t chunk_frames = AudioPipelineFormat::c_chunkFrames;
    while( m_renderedUpTo < m_decodedRead + taken && m_renderedUpTo + chunk_frames <= m_decoded.size() )
    {
      std::span<float> chunk( m_decoded.data() + m_renderedUpTo, chunk_frames );
      if( mp_processor )
        mp_processor->processRender( chunk );
      m_playbackLevel.addSamples( chunk );
      m_renderedUpTo += chunk_frames;
    }
    std::copy_n( m_decoded.begin() + static_cast<long long>( m_decodedRead ), taken, out.begin() );
    m_decodedRead += taken;
    out = out.subspan( taken );
  }
}

void AudioReceivePipeline::produceFramePeriod()
{
  const JitterBuffer::PullResult pulled = m_jitterBuffer.pull();
  // What a conceal, a recovery or silence lasts: the newest frame's duration, as the buffer counts it.
  m_frameSamples = AudioPipelineFormat::framesFor( m_jitterBuffer.frameMsecs() );
  int produced = -1;
  switch( pulled.kind )
  {
  case JitterBuffer::PullKind::Frame:
  {
    bool ok = false;
    const AudioMediaFrame frame = AudioMediaFrame::fromByteArray( pulled.payload, &ok );
    if( ok && !frame.isDecodable() )
    {
      // A newer sender's format or codec: never handed to the Opus decoder, whose state it would spoil. Concealed, the call goes on.
      if( frame.format() == AudioMediaFrame::c_format )
      {
        m_farEndMuted = frame.isMuted();
        m_farEndOnHold = frame.isOnHold();
      }
      ++m_unknownCodecFrames;
      produced = m_decoder.conceal( m_frameSamples, m_decoded );
      break;
    }
    if( ok )
    {
      m_farEndMuted = frame.isMuted();
      m_farEndOnHold = frame.isOnHold();
      produced = m_decoder.decode( frame.packet(), m_decoded );
    }
    if( produced < AudioCodecDuration::c_minSamples || produced > AudioCodecDuration::c_maxSamples )
    {
      // Corrupt: whatever its own duration, the packet gave nothing to play.
      m_decoded.clear();
      ++m_malformedFrames;
      produced = m_decoder.conceal( m_frameSamples, m_decoded );
    }
    break;
  }
  case JitterBuffer::PullKind::Recover:
  {
    bool ok = false;
    const AudioMediaFrame next = AudioMediaFrame::fromByteArray( pulled.payload, &ok );
    produced = ok && next.isDecodable() ? m_decoder.decodeFec( next.packet(), m_frameSamples, m_decoded ) : -1;
    if( produced < 0 )
      produced = m_decoder.conceal( m_frameSamples, m_decoded );
    break;
  }
  case JitterBuffer::PullKind::Conceal:
    produced = m_decoder.conceal( m_frameSamples, m_decoded );
    break;
  case JitterBuffer::PullKind::Silence:
    break;
  }
  if( produced <= 0 )
  {
    // Silence, or a decoder that failed even to conceal: one period of zeros.
    m_decoded.assign( static_cast<size_t>( m_frameSamples ), 0.0f );
  }
}
