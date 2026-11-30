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

#include "OpusFrameEncoder.h"
#include "AudioLog.h"
#include "AudioPipelineFormat.h"

#include <opus.h>

#include <algorithm>

OpusFrameEncoder::OpusFrameEncoder( const OpusEncoderConfig& config )
 : m_config( config.clamped() )
{
  int error = OPUS_OK;
  mp_encoder = opus_encoder_create( AudioPipelineFormat::c_sampleRate, AudioPipelineFormat::c_channelCount, OPUS_APPLICATION_VOIP, &error );
  if( error != OPUS_OK || !mp_encoder )
  {
    m_errorString = QString::fromLatin1( opus_strerror( error ) );
    qCWarning( lcAudio ) << "OpusFrameEncoder cannot create the encoder:" << qPrintable( m_errorString );
    mp_encoder = nullptr;
    return;
  }
  opus_encoder_ctl( mp_encoder, OPUS_SET_BITRATE( m_config.bitrateBps ) );
  opus_encoder_ctl( mp_encoder, OPUS_SET_VBR( m_config.vbr ? 1 : 0 ) );
  opus_encoder_ctl( mp_encoder, OPUS_SET_COMPLEXITY( m_config.complexity ) );
  opus_encoder_ctl( mp_encoder, OPUS_SET_SIGNAL( OPUS_SIGNAL_VOICE ) );
  opus_encoder_ctl( mp_encoder, OPUS_SET_INBAND_FEC( m_config.inbandFec ? 1 : 0 ) );
  opus_encoder_ctl( mp_encoder, OPUS_SET_PACKET_LOSS_PERC( m_config.expectedLossPercent ) );
  opus_encoder_ctl( mp_encoder, OPUS_SET_DTX( m_config.dtx ? 1 : 0 ) );
  opus_int32 lookahead = 0;
  opus_encoder_ctl( mp_encoder, OPUS_GET_LOOKAHEAD( &lookahead ) );
  m_lookaheadSamples = static_cast<int>( lookahead );
}

OpusFrameEncoder::~OpusFrameEncoder()
{
  if( mp_encoder )
    opus_encoder_destroy( mp_encoder );
}

int OpusFrameEncoder::frameSamples() const noexcept
{
  return AudioPipelineFormat::framesFor( m_config.frameMsecs );
}

QByteArray OpusFrameEncoder::encode( std::span<const float> frame )
{
  if( !mp_encoder || static_cast<int>( frame.size() ) != frameSamples() )
    return QByteArray();
  QByteArray packet( c_maxPacketBytes, Qt::Uninitialized );
  const opus_int32 bytes = opus_encode_float( mp_encoder, frame.data(), frameSamples(),
                                              reinterpret_cast<unsigned char*>( packet.data() ), c_maxPacketBytes );
  if( bytes < 0 )
  {
    qCWarning( lcAudio ) << "OpusFrameEncoder failed to encode a frame:" << opus_strerror( bytes );
    return QByteArray();
  }
  packet.truncate( bytes );
  return packet;
}

void OpusFrameEncoder::setBitrateBps( int bitrate_bps )
{
  m_config.bitrateBps = std::clamp( bitrate_bps, OpusEncoderConfig::c_minBitrateBps, OpusEncoderConfig::c_maxBitrateBps );
  if( mp_encoder )
    opus_encoder_ctl( mp_encoder, OPUS_SET_BITRATE( m_config.bitrateBps ) );
}

void OpusFrameEncoder::setExpectedLossPercent( int loss_percent )
{
  m_config.expectedLossPercent = std::clamp( loss_percent, 0, OpusEncoderConfig::c_maxExpectedLossPercent );
  if( mp_encoder )
    opus_encoder_ctl( mp_encoder, OPUS_SET_PACKET_LOSS_PERC( m_config.expectedLossPercent ) );
}

void OpusFrameEncoder::setFrameMsecs( int frame_msecs )
{
  OpusEncoderConfig config = m_config;
  config.frameMsecs = frame_msecs;
  m_config.frameMsecs = config.clamped().frameMsecs;
}

QString OpusFrameEncoder::libraryVersion()
{
  return QString::fromLatin1( opus_get_version_string() );
}
