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


#include "LiveChannelFrame.h"

#include <QCryptographicHash>
#include <QtEndian>

#include <array>
#include <cstring>

namespace
{
/** Wire-adjacent constant: every build derives the same fingerprint from the same key, so two sides agree on "the same key again". */
constexpr char c_fingerprintLabel[] = "beebeep-live-fp-v1";

// The plugin's bound fits the larger frame in one datagram.
static_assert( LiveChannelFrame::c_maxPayloadBytes + LiveChannelFrame::c_longHeaderSize + LiveChannelFrame::c_longTimestampSize + AesGcm::c_tagSize
               == LiveChannelFrame::c_maxDatagramBytes );

// The sample after the clear header is always there: at least a timestamp and the tag follow it.
static_assert( LiveChannelFrame::c_shortTimestampSize + AesGcm::c_tagSize >= LiveChannelSecretKeys::c_sampleSize );

/** Where the masked bytes start: the stream id, right after the marker and the receiver id. */
constexpr int c_maskedOffset = 1 + LiveChannelFrame::c_receiverIdSize;

/** @brief The unmasked header's bytes: the associated data, and the wire's before the mask. */
QByteArray headerBytes( quint32 receiver_id, quint8 stream_id, quint32 wire, bool long_sequence )
{
  QByteArray bytes( long_sequence ? LiveChannelFrame::c_longHeaderSize : LiveChannelFrame::c_shortHeaderSize, Qt::Uninitialized );
  uchar* out = reinterpret_cast<uchar*>( bytes.data() );
  *out++ = static_cast<uchar>( LiveChannelFrame::c_markerTag | LiveChannelFrame::c_markerProtected | ( long_sequence ? LiveChannelFrame::c_markerLong : 0 ) );
  qToBigEndian<quint32>( receiver_id, out );
  out += LiveChannelFrame::c_receiverIdSize;
  *out++ = stream_id;
  if( long_sequence )
    qToBigEndian<quint32>( wire, out );
  else
    qToBigEndian<quint16>( static_cast<quint16>( wire ), out );
  return bytes;
}

/** @brief XORs the frame's mask into its stream id and sequence, in place: the same call masks and unmasks. */
[[nodiscard]] bool applyMask( const LiveChannelSecretKeys& keys, quint8* datagram, int header_size )
{
  std::array<quint8, LiveChannelSecretKeys::c_maskSize> mask{};
  if( !keys.headerMask( datagram + header_size, mask ) )
    return false;
  const int masked = header_size - c_maskedOffset; // the stream id and 2 or 4 bytes of sequence
  for( int i = 0; i < masked; ++i )
    datagram[ c_maskedOffset + i ] ^= mask[ static_cast<std::size_t>( i ) ];
  return true;
}
} // anonymous namespace

QByteArray LiveChannelFrame::fingerprintOf( const quint8* secret )
{
  QCryptographicHash hash( QCryptographicHash::Sha256 );
  hash.addData( QByteArrayView( c_fingerprintLabel, static_cast<qsizetype>( sizeof( c_fingerprintLabel ) - 1 ) ) );
  hash.addData( QByteArrayView( reinterpret_cast<const char*>( secret ), LiveChannelSecretKeys::c_secretSize ) );
  return hash.result().left( c_fingerprintSize );
}

std::array<quint8, AesGcm::c_nonceSize> LiveChannelFrame::nonceFor( Direction direction, quint8 stream_id, quint32 counter ) noexcept
{
  std::array<quint8, AesGcm::c_nonceSize> nonce{};
  nonce[ 0 ] = static_cast<quint8>( direction );
  nonce[ 1 ] = stream_id;
  qToBigEndian<quint32>( counter, nonce.data() + AesGcm::c_nonceSize - 4 );
  return nonce;
}

QByteArray LiveChannelFrame::seal( const LiveChannelSecretKeys& keys, Direction direction, quint32 receiver_id, quint8 stream_id, quint32 counter, bool long_sequence,
                                   quint32 timestamp_msecs, const QByteArray& payload )
{
  if( payload.size() > c_maxPayloadBytes || counter == 0 )
    return {};

  QByteArray plaintext( long_sequence ? c_longTimestampSize : c_shortTimestampSize, Qt::Uninitialized );
  if( long_sequence )
    qToBigEndian<quint32>( timestamp_msecs, plaintext.data() );
  else
    qToBigEndian<quint16>( static_cast<quint16>( timestamp_msecs ), plaintext.data() );
  plaintext.append( payload );

  QByteArray datagram = headerBytes( receiver_id, stream_id, wireSequence( counter, long_sequence ), long_sequence );
  const qsizetype header_size = datagram.size();
  datagram.resize( header_size + plaintext.size() + AesGcm::c_tagSize );
  quint8* const ciphertext = reinterpret_cast<quint8*>( datagram.data() ) + header_size;
  quint8* const tag = ciphertext + plaintext.size();
  const std::array<quint8, AesGcm::c_nonceSize> nonce = nonceFor( direction, stream_id, counter );
  if( !AesGcm::encrypt( keys.sealKey(), nonce.data(),
                        reinterpret_cast<const quint8*>( datagram.constData() ), static_cast<int>( header_size ),
                        reinterpret_cast<const quint8*>( plaintext.constData() ), plaintext.size(),
                        ciphertext, tag ) )
    return {};
  // Sealed over the unmasked header; the mask goes on after, drawn from the ciphertext.
  if( !applyMask( keys, reinterpret_cast<quint8*>( datagram.data() ), static_cast<int>( header_size ) ) )
    return {};
  return datagram;
}

std::optional<LiveChannelFrame::Header> LiveChannelFrame::readHeader( const QByteArray& datagram, Rejection* rejection )
{
  const auto reject = [ rejection ]( Rejection why ) -> std::optional<Header>
  {
    if( rejection != nullptr )
      *rejection = why;
    return std::nullopt;
  };

  if( datagram.isEmpty() )
    return reject( Rejection::TooShort );
  const uchar* in = reinterpret_cast<const uchar*>( datagram.constData() );
  const quint8 marker = *in++;
  if( ( marker & c_markerTagMask ) != c_markerTag )
    return reject( Rejection::BadMarker );
  if( ( marker & c_markerLayoutMask ) != 0 )
    return reject( Rejection::UnknownFormat );
  // H is required; the reserved bit and Reliable stay refused until a negotiated format gives them a meaning: refused here, they stay usable.
  if( ( marker & c_markerProtected ) == 0 || ( marker & ( c_markerReserved | c_markerReliable ) ) != 0 )
    return reject( Rejection::BadFlags );

  Header header;
  header.longSequence = ( marker & c_markerLong ) != 0;
  header.size = header.longSequence ? c_longHeaderSize : c_shortHeaderSize;
  const int timestamp_size = header.longSequence ? c_longTimestampSize : c_shortTimestampSize;
  if( datagram.size() < header.size + timestamp_size + AesGcm::c_tagSize )
    return reject( Rejection::TooShort );
  header.receiverId = qFromBigEndian<quint32>( in );

  if( rejection != nullptr )
    *rejection = Rejection::None;
  return header;
}

bool LiveChannelFrame::unmask( const LiveChannelSecretKeys& keys, const QByteArray& datagram, Header& header )
{
  if( datagram.size() < header.size + LiveChannelSecretKeys::c_sampleSize )
    return false;
  const quint8* const bytes = reinterpret_cast<const quint8*>( datagram.constData() );
  std::array<quint8, LiveChannelSecretKeys::c_maskSize> mask{};
  if( !keys.headerMask( bytes + header.size, mask ) )
    return false;
  std::array<quint8, LiveChannelSecretKeys::c_maskSize> clear{};
  for( int i = 0; i < header.size - c_maskedOffset; ++i )
    clear[ static_cast<std::size_t>( i ) ] = bytes[ c_maskedOffset + i ] ^ mask[ static_cast<std::size_t>( i ) ];
  const uchar* in = clear.data();
  header.streamId = *in++;
  header.wireSequence = header.longSequence ? qFromBigEndian<quint32>( in ) : qFromBigEndian<quint16>( in );
  // A counter starts at 1: an L frame of 0 is never sealed. A short frame of 0 is a counter that crossed 2^16, fine.
  if( header.longSequence && header.wireSequence == 0 )
    return false;
  header.unmasked = true;
  return true;
}

LiveChannelFrame::Opened LiveChannelFrame::open( const LiveChannelSecretKeys& keys, Direction direction, const Header& header, quint32 counter, const QByteArray& datagram,
                                                  bool* ok )
{
  *ok = false;
  const qsizetype ciphertext_size = datagram.size() - header.size - AesGcm::c_tagSize;
  const int timestamp_size = header.longSequence ? c_longTimestampSize : c_shortTimestampSize;
  if( !header.unmasked || ciphertext_size < timestamp_size || counter == 0 )
    return {};

  // The associated data is the header as sealed: unmasked, made again from what unmask() read.
  const QByteArray aad = headerBytes( header.receiverId, header.streamId, header.wireSequence, header.longSequence );
  const quint8* const ciphertext = reinterpret_cast<const quint8*>( datagram.constData() ) + header.size;
  const quint8* const tag = ciphertext + ciphertext_size;
  const std::array<quint8, AesGcm::c_nonceSize> nonce = nonceFor( direction, header.streamId, counter );
  QByteArray plaintext( ciphertext_size, Qt::Uninitialized );
  if( !AesGcm::decrypt( keys.sealKey(), nonce.data(), reinterpret_cast<const quint8*>( aad.constData() ), static_cast<int>( aad.size() ), ciphertext, ciphertext_size, tag,
                        reinterpret_cast<quint8*>( plaintext.data() ) ) )
    return {};
  Opened opened;
  opened.wireTimestamp = header.longSequence ? qFromBigEndian<quint32>( plaintext.constData() ) : qFromBigEndian<quint16>( plaintext.constData() );
  opened.payload = plaintext.mid( timestamp_size );
  *ok = true;
  return opened;
}
