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

#include "OggOpusReader.h"
#include "OpusFrameDecoder.h"

#include <QDataStream>
#include <QIODevice>

#include <ogg/ogg.h>

#include <algorithm>

namespace
{

/** @brief Fills stream's header fields from an OpusHead packet; false if it is not one. */
bool parseOpusHead( const QByteArray& packet, OggOpusStream& stream )
{
  if( packet.size() < 19 || !packet.startsWith( "OpusHead" ) )
    return false;
  QDataStream data( packet.mid( 8 ) );
  data.setByteOrder( QDataStream::LittleEndian );
  quint8 version = 0;
  quint8 channels = 0;
  quint16 pre_skip = 0;
  quint32 rate = 0;
  qint16 gain = 0;
  quint8 family = 0;
  data >> version >> channels >> pre_skip >> rate >> gain >> family;
  // Versions 0-15 share this layout; a higher major version is another format.
  if( data.status() != QDataStream::Ok || version > 15 || channels == 0 )
    return false;
  stream.version = version;
  stream.channelCount = channels;
  stream.preSkip = pre_skip;
  stream.inputSampleRate = rate;
  stream.outputGain = gain;
  stream.channelMappingFamily = family;
  return true;
}

/** @brief Reads the vendor string of an OpusTags packet; false if it is not one. */
bool parseOpusTags( const QByteArray& packet, OggOpusStream& stream )
{
  if( packet.size() < 16 || !packet.startsWith( "OpusTags" ) )
    return false;
  QDataStream data( packet.mid( 8 ) );
  data.setByteOrder( QDataStream::LittleEndian );
  quint32 vendor_size = 0;
  data >> vendor_size;
  if( data.status() != QDataStream::Ok || vendor_size > static_cast<quint32>( packet.size() - 12 ) )
    return false;
  stream.vendor = packet.mid( 12, vendor_size );
  return true;
}

} // namespace

bool OggOpusReader::walk( const QByteArray& bytes, OggOpusStream& header, const PacketHandler& on_packet )
{
  header = OggOpusStream();
  ogg_sync_state sync;
  ogg_sync_init( &sync );
  char* buffer = ogg_sync_buffer( &sync, static_cast<long>( bytes.size() ) );
  std::copy( bytes.constBegin(), bytes.constEnd(), buffer );
  ogg_sync_wrote( &sync, static_cast<long>( bytes.size() ) );

  ogg_stream_state logical;
  bool logical_started = false;
  int serial = 0;
  int header_packets = 0;
  bool headers_ok = true;
  bool wanted_more = true;
  ogg_page page;
  while( headers_ok && wanted_more && ogg_sync_pageout( &sync, &page ) == 1 )
  {
    if( !logical_started )
    {
      if( !ogg_page_bos( &page ) )
        continue;
      serial = ogg_page_serialno( &page );
      ogg_stream_init( &logical, serial );
      logical_started = true;
    }
    if( ogg_page_serialno( &page ) != serial || ogg_stream_pagein( &logical, &page ) != 0 )
      continue;
    if( ogg_page_granulepos( &page ) >= 0 && header_packets >= 2 )
      header.finalGranulePosition = ogg_page_granulepos( &page );
    ogg_packet packet;
    int result = 0;
    while( ( result = ogg_stream_packetout( &logical, &packet ) ) != 0 )
    {
      if( result < 0 )
        continue; // a hole in the data: the packets around it still count
      if( header_packets >= 2 )
      {
        // Only as wanted: a walk for the length copies no audio packet at all.
        if( on_packet && !on_packet( QByteArray( reinterpret_cast<const char*>( packet.packet ), static_cast<qsizetype>( packet.bytes ) ) ) )
        {
          wanted_more = false;
          break;
        }
        continue;
      }
      const QByteArray data( reinterpret_cast<const char*>( packet.packet ), static_cast<qsizetype>( packet.bytes ) );
      headers_ok = header_packets == 0 ? parseOpusHead( data, header ) : parseOpusTags( data, header );
      if( !headers_ok )
        break;
      ++header_packets;
    }
    if( ogg_page_eos( &page ) )
      break;
  }
  if( logical_started )
    ogg_stream_clear( &logical );
  ogg_sync_clear( &sync );

  if( !headers_ok || header_packets < 2 )
  {
    header = OggOpusStream();
    return false;
  }
  return true;
}

OggOpusStream OggOpusReader::read( const QByteArray& bytes, bool* ok )
{
  if( ok )
    *ok = false;
  OggOpusStream stream;
  QList<QByteArray> packets;
  if( !walk( bytes, stream, [ &packets ]( const QByteArray& packet ) { packets.append( packet ); return true; } ) )
    return OggOpusStream();
  stream.packets = std::move( packets );
  if( ok )
    *ok = true;
  return stream;
}

std::vector<float> OggOpusReader::decode( const OggOpusStream& stream, bool* ok )
{
  if( ok )
    *ok = false;
  std::vector<float> samples;
  OpusFrameDecoder decoder;
  if( !decoder.isValid() )
    return samples;
  for( const QByteArray& packet : stream.packets )
  {
    if( decoder.decode( packet, samples ) < 0 )
      return std::vector<float>();
  }
  const size_t pre_skip = std::min( samples.size(), static_cast<size_t>( stream.preSkip ) );
  samples.erase( samples.begin(), samples.begin() + static_cast<long long>( pre_skip ) );
  if( stream.finalGranulePosition > 0 && samples.size() > static_cast<size_t>( stream.sampleCount() ) )
    samples.resize( static_cast<size_t>( stream.sampleCount() ) );
  if( ok )
    *ok = true;
  return samples;
}
