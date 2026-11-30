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

#include "OpusFrameDecoder.h"
#include "AudioLog.h"
#include "AudioPipelineFormat.h"

#include <opus.h>

#include <algorithm>

OpusFrameDecoder::OpusFrameDecoder( int complexity )
{
  int error = OPUS_OK;
  mp_decoder = opus_decoder_create( AudioPipelineFormat::c_sampleRate, AudioPipelineFormat::c_channelCount, &error );
  if( error != OPUS_OK || !mp_decoder )
  {
    m_errorString = QString::fromLatin1( opus_strerror( error ) );
    qCWarning( lcAudio ) << "OpusFrameDecoder cannot create the decoder:" << qPrintable( m_errorString );
    mp_decoder = nullptr;
    return;
  }
  if( complexity > 0 && opus_decoder_ctl( mp_decoder, OPUS_SET_COMPLEXITY( std::clamp( complexity, 0, 10 ) ) ) != OPUS_OK )
    qCWarning( lcAudio ) << "OpusFrameDecoder: libopus refused the decoder complexity" << complexity;
}

OpusFrameDecoder::~OpusFrameDecoder()
{
  if( mp_decoder )
    opus_decoder_destroy( mp_decoder );
}

int OpusFrameDecoder::decode( const QByteArray& packet, std::vector<float>& output )
{
  if( packet.isEmpty() )
    return -1;
  return decodeInto( reinterpret_cast<const unsigned char*>( packet.constData() ), static_cast<int>( packet.size() ),
                     c_maxFrameSamples, false, output );
}

int OpusFrameDecoder::decodeFec( const QByteArray& next_packet, int frame_samples, std::vector<float>& output )
{
  if( next_packet.isEmpty() )
    return conceal( frame_samples, output );
  return decodeInto( reinterpret_cast<const unsigned char*>( next_packet.constData() ), static_cast<int>( next_packet.size() ),
                     frame_samples, true, output );
}

int OpusFrameDecoder::conceal( int frame_samples, std::vector<float>& output )
{
  return decodeInto( nullptr, 0, frame_samples, false, output );
}

int OpusFrameDecoder::decodeInto( const unsigned char* data, int bytes, int frame_samples, bool fec, std::vector<float>& output )
{
  if( !mp_decoder || frame_samples <= 0 || frame_samples > c_maxFrameSamples )
    return -1;
  const size_t start = output.size();
  output.resize( start + static_cast<size_t>( frame_samples ) );
  const int decoded = opus_decode_float( mp_decoder, data, bytes, output.data() + start, frame_samples, fec ? 1 : 0 );
  if( decoded < 0 )
  {
    output.resize( start );
    // The far end's bytes: said once, then once in c_failureLogInterval.
    if( m_failures++ % c_failureLogInterval == 0 )
      qCWarning( lcAudio ) << "OpusFrameDecoder failed to decode:" << opus_strerror( decoded ) << "-- failures so far:" << m_failures;
    return decoded;
  }
  output.resize( start + static_cast<size_t>( decoded ) );
  return decoded;
}

void OpusFrameDecoder::reset()
{
  if( mp_decoder )
    opus_decoder_ctl( mp_decoder, OPUS_RESET_STATE );
}
