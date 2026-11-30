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

#include "OggOpusWriter.h"
#include "AudioPipelineFormat.h"
#include "OpusFrameEncoder.h"

#include <QDataStream>
#include <QIODevice>

#include <ogg/ogg.h>

#include <algorithm>

struct OggOpusWriter::Stream
{
  ogg_stream_state state;
};

OggOpusWriter::OggOpusWriter( QIODevice* device, int pre_skip, quint32 serial_number )
 : mp_device( device ),
   m_preSkip( pre_skip ),
   mp_stream( std::make_unique<Stream>() )
{
  m_streamInitialised = ogg_stream_init( &mp_stream->state, static_cast<int>( serial_number ) ) == 0;
  if( !m_streamInitialised )
    m_errorString = QStringLiteral( "libogg cannot start a stream" );
}

OggOpusWriter::~OggOpusWriter()
{
  if( m_streamInitialised )
    ogg_stream_clear( &mp_stream->state );
}

QByteArray OggOpusWriter::opusHead( int pre_skip )
{
  QByteArray head( "OpusHead" );
  QDataStream stream( &head, QIODevice::WriteOnly | QIODevice::Append );
  stream.setByteOrder( QDataStream::LittleEndian );
  stream << quint8( 1 )                                                  // version
         << quint8( AudioPipelineFormat::c_channelCount )
         << quint16( pre_skip )
         << quint32( AudioPipelineFormat::c_sampleRate )                 // the input's rate, informative
         << qint16( 0 )                                                  // output gain
         << quint8( 0 );                                                 // channel mapping family: mono or stereo
  return head;
}

QByteArray OggOpusWriter::opusTags( const QByteArray& vendor )
{
  QByteArray tags( "OpusTags" );
  QDataStream stream( &tags, QIODevice::WriteOnly | QIODevice::Append );
  stream.setByteOrder( QDataStream::LittleEndian );
  stream << quint32( vendor.size() );
  stream.writeRawData( vendor.constData(), static_cast<int>( vendor.size() ) );
  stream << quint32( 0 ); // no user comment
  return tags;
}

bool OggOpusWriter::writeHeaders()
{
  if( !m_streamInitialised || m_headersWritten )
    return false;
  // Each header ends its page (RFC 7845 section 3): flushed at once.
  if( !submit( opusHead( m_preSkip ), 0, true, false, true ) )
    return false;
  if( !submit( opusTags( OpusFrameEncoder::libraryVersion().toUtf8() ), 0, false, false, true ) )
    return false;
  m_headersWritten = true;
  return true;
}

bool OggOpusWriter::writePacket( const QByteArray& packet, int packet_samples )
{
  if( !m_headersWritten || m_finished )
    return false;
  if( m_hasHeldPacket && !submit( m_heldPacket, m_heldGranule, false, false, false ) )
    return false;
  m_decodedSamples += packet_samples;
  m_heldPacket = packet;
  m_heldGranule = m_decodedSamples;
  m_heldSamples = packet_samples;
  m_hasHeldPacket = true;
  return true;
}

bool OggOpusWriter::finish( qint64 recorded_samples )
{
  if( !m_headersWritten || m_finished || !m_hasHeldPacket )
    return false;
  m_finished = true;
  // The true end, never past what the packets decode to, never before the
  // held packet's start: a stream may trim no more than its last packet.
  const qint64 held_start = m_heldGranule - m_heldSamples;
  const qint64 end = std::clamp( static_cast<qint64>( m_preSkip ) + recorded_samples, held_start, m_heldGranule );
  return submit( m_heldPacket, end, false, true, true );
}

bool OggOpusWriter::submit( const QByteArray& packet, qint64 granule_position, bool begin_of_stream, bool end_of_stream, bool flush )
{
  ogg_packet ogg;
  ogg.packet = reinterpret_cast<unsigned char*>( const_cast<char*>( packet.constData() ) );
  ogg.bytes = static_cast<long>( packet.size() );
  ogg.b_o_s = begin_of_stream ? 1 : 0;
  ogg.e_o_s = end_of_stream ? 1 : 0;
  ogg.granulepos = granule_position;
  ogg.packetno = m_packetNumber++;
  if( ogg_stream_packetin( &mp_stream->state, &ogg ) != 0 )
  {
    m_errorString = QStringLiteral( "libogg refused a packet" );
    return false;
  }
  return writePages( flush );
}

bool OggOpusWriter::writePages( bool flush )
{
  ogg_page page;
  while( flush ? ogg_stream_flush( &mp_stream->state, &page ) != 0 : ogg_stream_pageout( &mp_stream->state, &page ) != 0 )
  {
    if( mp_device->write( reinterpret_cast<const char*>( page.header ), page.header_len ) != page.header_len
        || mp_device->write( reinterpret_cast<const char*>( page.body ), page.body_len ) != page.body_len )
    {
      m_errorString = mp_device->errorString();
      return false;
    }
  }
  return true;
}
