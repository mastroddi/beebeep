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

#include "E2EIdentityKeyExchange.h"
#include "Ed25519Utils.h"
#include "X25519Utils.h"

#include <QtCore/QCryptographicHash>

#include <openssl/crypto.h>
#include <openssl/rand.h>

namespace
{

void secureZero( QByteArray& bytes ) noexcept
{
  if( !bytes.isEmpty() )
    OPENSSL_cleanse( bytes.data(), static_cast<std::size_t>( bytes.size() ) );
}

} // anonymous namespace

E2EIdentityKeyExchange::E2EIdentityKeyExchange( const QByteArray& root_secret )
{
  QByteArray seed;
  QByteArray private_key;
  QByteArray public_key;
  if( root_secret.size() != Ed25519Utils::c_seedSize || !Ed25519Utils::deriveSeed( root_secret, seed )
      || !Ed25519Utils::x25519PrivateKeyFromSeed( seed, private_key ) || !X25519Utils::publicKeyFromPrivateKey( private_key, public_key ) )
  {
    secureZero( seed );
    secureZero( private_key );
    return;
  }
  secureZero( seed );
  m_rootSecret = root_secret;
  m_privateKey = std::move( private_key );
  m_publicKey = std::move( public_key );
}

E2EIdentityKeyExchange E2EIdentityKeyExchange::generate()
{
  QByteArray root( Ed25519Utils::c_seedSize, Qt::Uninitialized );
  if( RAND_bytes( reinterpret_cast<unsigned char*>( root.data() ), static_cast<int>( root.size() ) ) != 1 )
    return E2EIdentityKeyExchange( QByteArray() );
  E2EIdentityKeyExchange identity( root );
  secureZero( root );
  return identity;
}

bool E2EIdentityKeyExchange::computeSharedSecretWith( const QByteArray& peer_public_key, QByteArray& out_shared_key ) const
{
  QByteArray raw_secret;
  if( !X25519Utils::computeSharedSecret( m_privateKey, peer_public_key, raw_secret ) )
    return false;

  // Raw ECDH/X25519 output is not uniformly random: hash it before it is
  // ever used as an AES key.
  out_shared_key = QCryptographicHash::hash( raw_secret, QCryptographicHash::Sha256 );
  secureZero( raw_secret );

  return true;
}

bool E2EIdentityKeyExchange::computeRawSecretWith( const QByteArray& peer_public_key, QByteArray& out_raw_secret ) const
{
  return X25519Utils::computeSharedSecret( m_privateKey, peer_public_key, out_raw_secret );
}
