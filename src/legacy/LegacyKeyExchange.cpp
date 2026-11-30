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

#include "LegacyKeyExchange.h"
#include "vendor/ECDH.h"

#include <QCryptographicHash>
#include <QRandomGenerator>
#include <QStringList>

#include <openssl/crypto.h>

#include <array>

namespace
{

constexpr QChar c_publicKeySeparator( ':' );

/** Below this negotiated datastream version the old generation hashed the shared key with SHA1. */
constexpr int c_sha3DatastreamVersion = 13;

void secureZero( char* bytes, qsizetype size ) noexcept
{
  if( bytes && size > 0 )
    OPENSSL_cleanse( bytes, static_cast<std::size_t>( size ) );
}

} // namespace

static_assert( LegacyKeyExchange::c_privateKeySize == ECDH_PRIVATE_KEY_SIZE );
static_assert( LegacyKeyExchange::c_publicKeySize == ECDH_PUBLIC_KEY_SIZE );

LegacyKeyExchange::~LegacyKeyExchange()
{
  reset();
}

void LegacyKeyExchange::create()
{
  reset();
  m_privateKey.resize( c_privateKeySize );
  for( char& byte : m_privateKey )
    byte = static_cast<char>( QRandomGenerator::system()->bounded( 256 ) );
  computePublicKey();
}

bool LegacyKeyExchange::createFromPrivateKey( const QByteArray& private_key )
{
  reset();
  if( private_key.size() != c_privateKeySize )
    return false;

  m_privateKey = private_key;
  m_privateKey.detach();
  computePublicKey();
  return true;
}

QByteArray LegacyKeyExchange::privateKey() const
{
  return m_privateKey;
}

void LegacyKeyExchange::computePublicKey()
{
  std::array<quint8, c_publicKeySize> public_key {};
  LegacyEcdh::generatePublicKey( public_key.data(), reinterpret_cast<quint8*>( m_privateKey.data() ) );

  QStringList sl_public_key;
  for( const quint8 byte : public_key )
    sl_public_key.append( QString::number( byte ) );
  m_publicKey = sl_public_key.join( c_publicKeySeparator );
}

bool LegacyKeyExchange::generateSharedKey( const QString& other_public_key )
{
  secureZero( m_sharedKey.data(), m_sharedKey.size() );
  m_sharedKey.clear();

  if( m_privateKey.size() != c_privateKeySize || other_public_key.isEmpty() )
    return false;

  const QStringList sl_other_public_key = other_public_key.split( c_publicKeySeparator );
  if( sl_other_public_key.size() != c_publicKeySize )
    return false;

  std::array<quint8, c_publicKeySize> u_other_public_key {};
  for( int i = 0; i < c_publicKeySize; i++ )
  {
    bool ok = false;
    const uint value = sl_other_public_key.at( i ).toUInt( &ok );
    if( !ok || value > 255 )
      return false;
    u_other_public_key[ i ] = static_cast<quint8>( value );
  }

  std::array<quint8, c_publicKeySize> u_shared_key {};
  if( !LegacyEcdh::generateSharedKey( reinterpret_cast<const quint8*>( m_privateKey.constData() ), u_other_public_key.data(), u_shared_key.data() ) )
    return false;

  QByteArray shared_key;
  for( const quint8 byte : u_shared_key )
    shared_key.append( QByteArray::number( byte ) );
  m_sharedKey = shared_key.toBase64( QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals );

  secureZero( shared_key.data(), shared_key.size() );
  secureZero( reinterpret_cast<char*>( u_shared_key.data() ), u_shared_key.size() );
  return true;
}

QByteArray LegacyKeyExchange::cipherKey( const QByteArray& shared_key, int datastream_version )
{
  if( shared_key.isEmpty() )
    return QByteArray();

  QCryptographicHash ch( datastream_version < c_sha3DatastreamVersion ? QCryptographicHash::Sha1 : QCryptographicHash::Sha3_256 );
  ch.addData( shared_key );
  return ch.result().toHex(); // must be in HEX
}

void LegacyKeyExchange::reset()
{
  secureZero( m_privateKey.data(), m_privateKey.size() );
  secureZero( m_sharedKey.data(), m_sharedKey.size() );
  m_privateKey.clear();
  m_publicKey.clear();
  m_sharedKey.clear();
}
