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

#include "LinkFrameSeal.h"
#include "AesGcm.h"
#include "FrameCompression.h"
#include "FrameLimits.h"
#include "Message.h"

#include <QtEndian>

#include <openssl/crypto.h>

#include <algorithm>

namespace
{

constexpr int c_counterOffset = AesGcm::c_nonceSize - static_cast<int>( sizeof( quint64 ) );

static_assert( LinkFrameSeal::c_encryptionOverhead == 1 + AesGcm::c_tagSize );

/** @brief 4 zero bytes and the counter, big-endian: the same number never twice under one key. */
void nonceFor( quint64 counter, quint8* nonce ) noexcept
{
  std::fill( nonce, nonce + c_counterOffset, quint8( 0 ) );
  qToBigEndian( counter, nonce + c_counterOffset );
}

/** @brief A deep copy: the seal's key never shares its bytes with the caller's array. */
QByteArray ownCopy( const QByteArray& key )
{
  return QByteArray( key.constData(), key.size() );
}

} // anonymous namespace

LinkFrameSeal::~LinkFrameSeal()
{
  wipeKeys();
}

void LinkFrameSeal::start( bool compressed, bool encrypted, const QByteArray& send_key, const QByteArray& receive_key )
{
  wipeKeys();
  m_isCompressed = compressed;
  m_isEncrypted = encrypted;
  if( encrypted )
  {
    m_sendKey = ownCopy( send_key );
    m_receiveKey = ownCopy( receive_key );
  }
  m_sendCounter = 0;
  m_receiveCounter = 0;
  m_smartCompression = SmartFrameCompression();
  m_isStarted = true;
}

void LinkFrameSeal::stop()
{
  wipeKeys();
  m_isStarted = false;
}

void LinkFrameSeal::wipeKeys() noexcept
{
  for( QByteArray* key : { &m_sendKey, &m_receiveKey } )
  {
    if( !key->isEmpty() )
      OPENSSL_cleanse( key->data(), static_cast<std::size_t>( key->size() ) );
    key->clear();
  }
}

int LinkFrameSeal::encryptionOverhead() const noexcept
{
  return m_isEncrypted ? c_encryptionOverhead : 0;
}

QByteArray LinkFrameSeal::pack( const QByteArray& message_bytes )
{
  if( !m_isStarted || message_bytes.size() > FrameLimits::c_maxUncompressedBytes )
    return QByteArray();
  if( !m_isCompressed )
    return message_bytes;

  const Message::Type type = Message::peekType( message_bytes );
  const bool worth_a_trial = message_bytes.size() >= FrameCompression::c_minCompressedBytes;
  const bool tried = worth_a_trial && m_smartCompression.takeTrial( type );
  bool deflated = false;
  QByteArray packed = FrameCompression::pack( message_bytes, tried, &deflated );
  if( tried )
    m_smartCompression.noteTrial( type, deflated );
  return packed;
}

QByteArray LinkFrameSeal::encrypt( const QByteArray& packed )
{
  if( !m_isStarted )
    return QByteArray();
  if( !m_isEncrypted )
    return packed;
  if( m_sendKey.size() != AesGcm::c_keySize || m_sendCounter >= c_maxFramesPerDirection )
    return QByteArray();

  QByteArray frame( c_encryptionOverhead + packed.size(), Qt::Uninitialized );
  quint8* const data = reinterpret_cast<quint8*>( frame.data() );
  data[ 0 ] = c_frameFormatVersion;
  quint8 nonce[ AesGcm::c_nonceSize ];
  nonceFor( m_sendCounter, nonce );
  if( !AesGcm::encrypt( reinterpret_cast<const quint8*>( m_sendKey.constData() ), nonce, data, 1,
                        reinterpret_cast<const quint8*>( packed.constData() ), packed.size(),
                        data + 1, data + 1 + packed.size() ) )
    return QByteArray();

  ++m_sendCounter;
  return frame;
}

QByteArray LinkFrameSeal::seal( const QByteArray& message_bytes )
{
  const QByteArray packed = pack( message_bytes );
  if( packed.isNull() )
    return QByteArray();
  return encrypt( packed );
}

QByteArray LinkFrameSeal::open( const QByteArray& payload, Failure* failure )
{
  Q_ASSERT( failure != nullptr );
  *failure = Failure::None;
  if( !m_isStarted )
  {
    *failure = Failure::Authentication;
    return QByteArray();
  }

  QByteArray bytes = payload;
  if( m_isEncrypted )
  {
    const quint8* const data = reinterpret_cast<const quint8*>( payload.constData() );
    if( payload.size() < c_encryptionOverhead || data[ 0 ] != c_frameFormatVersion
        || m_receiveKey.size() != AesGcm::c_keySize || m_receiveCounter >= c_maxFramesPerDirection )
    {
      *failure = Failure::Authentication;
      return QByteArray();
    }

    const qsizetype ciphertext_size = payload.size() - c_encryptionOverhead;
    bytes = QByteArray( ciphertext_size, Qt::Uninitialized );
    quint8 nonce[ AesGcm::c_nonceSize ];
    nonceFor( m_receiveCounter, nonce );
    if( !AesGcm::decrypt( reinterpret_cast<const quint8*>( m_receiveKey.constData() ), nonce, data, 1,
                          data + 1, ciphertext_size, data + 1 + ciphertext_size,
                          reinterpret_cast<quint8*>( bytes.data() ) ) )
    {
      if( !bytes.isEmpty() )
        OPENSSL_cleanse( bytes.data(), static_cast<std::size_t>( bytes.size() ) );
      *failure = Failure::Authentication;
      return QByteArray();
    }
    ++m_receiveCounter;
  }

  if( m_isCompressed )
  {
    bool unpacked = false;
    bytes = FrameCompression::unpack( bytes, &unpacked );
    if( !unpacked )
    {
      *failure = Failure::Unpack;
      return QByteArray();
    }
  }
  return bytes;
}
