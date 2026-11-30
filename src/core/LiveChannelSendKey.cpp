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


#include "LiveChannelSendKey.h"
#include "PluginSessionControlPayload.h"

#include <QRandomGenerator>

#include <openssl/crypto.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>

namespace
{

// The per-key limit holds only for frames of at most 2^11 bytes.
static_assert( LiveChannelFrame::c_maxDatagramBytes <= 2048 );

} // anonymous namespace

std::unique_ptr<LiveChannelSendKey> LiveChannelSendKey::mint( LiveChannelFrame::Direction direction, const KeySource& key_source, quint64 max_sealed_frames,
                                                             quint32 first_counter )
{
  std::unique_ptr<LiveChannelSendKey> key( new LiveChannelSendKey( direction, std::min( max_sealed_frames, c_maxSealedFrames ) ) );
  key->m_nextSequence.fill( std::max<quint32>( first_counter, 1 ) );
  for( int draw = 0; draw < c_maxMintDraws; ++draw )
  {
    key_source( key->m_key.data(), LiveChannelSecretKeys::c_secretSize );
    key->mp_keys = LiveChannelSecretKeys::derive( key->m_key.data() );
    if( !key->mp_keys )
      return nullptr;
    if( key->mp_keys->idsAreUsable() )
    {
      key->m_fingerprint = LiveChannelFrame::fingerprintOf( key->m_key.data() );
      return key;
    }
  }
  return nullptr;
}

LiveChannelSendKey::KeySource LiveChannelSendKey::systemKeySource()
{
  return []( quint8* out, int size )
  {
    // Words drawn into an aligned buffer, then copied byte by byte: out has no alignment guarantee, and size need not be a multiple of 4.
    std::array<quint32, 16> words{};
    for( int done = 0; done < size; )
    {
      QRandomGenerator::system()->fillRange( words.data(), static_cast<qsizetype>( words.size() ) );
      const int chunk = std::min( size - done, static_cast<int>( sizeof( words ) ) );
      std::memcpy( out + done, words.data(), static_cast<std::size_t>( chunk ) );
      done += chunk;
    }
    OPENSSL_cleanse( words.data(), sizeof( words ) );
  };
}

LiveChannelSendKey::LiveChannelSendKey( LiveChannelFrame::Direction direction, quint64 max_sealed_frames )
 : m_direction( direction ),
   m_maxSealedFrames( max_sealed_frames )
{
  m_nextSequence.fill( 1 );
}

LiveChannelSendKey::~LiveChannelSendKey()
{
  OPENSSL_cleanse( m_key.data(), m_key.size() );
}

void LiveChannelSendKey::writeMaterialInto( PluginSessionControlPayload& control ) const
{
  control.setLiveChannelDirectionKey( QByteArray( reinterpret_cast<const char*>( m_key.data() ), static_cast<qsizetype>( m_key.size() ) ) );
}

QByteArray LiveChannelSendKey::seal( quint32 receiver_id, quint8 stream_id, quint32 timestamp_msecs, const QByteArray& payload, bool force_long,
                                    quint32 long_gap_msecs )
{
  quint32& next = m_nextSequence[ stream_id ];
  if( next == 0 || exhausted() || payload.size() > LiveChannelFrame::c_maxPayloadBytes )
    return {};

  const bool after_a_gap = next > 1 && timestamp_msecs - m_lastTimestamp[ stream_id ] > long_gap_msecs;
  const bool long_sequence = force_long || next < 4 || ( next & 0xFFu ) == 0 || after_a_gap;
  const QByteArray datagram = LiveChannelFrame::seal( *mp_keys, m_direction, receiver_id, stream_id, next, long_sequence, timestamp_msecs, payload );
  if( datagram.isEmpty() )
    return {};
  m_lastTimestamp[ stream_id ] = timestamp_msecs;
  // Consumed only once sealed: a refused payload costs no sequence. The top is used once, then the stream is over under this key.
  next = next == std::numeric_limits<quint32>::max() ? 0 : next + 1;
  ++m_sealedFrames;
  return datagram;
}

quint32 LiveChannelSendKey::lastSequence( quint8 stream_id ) const noexcept
{
  const quint32 next = m_nextSequence[ stream_id ];
  return next == 0 ? std::numeric_limits<quint32>::max() : next - 1;
}
