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

#include "SigningIdentity.h"
#include "E2EIdentityKeyExchange.h"
#include "Ed25519Utils.h"
#include "Log.h"

#include <QRandomGenerator>

#include <openssl/crypto.h>

#include <array>

SigningIdentity::~SigningIdentity()
{
  if( !m_seed.isEmpty() )
    OPENSSL_cleanse( m_seed.data(), static_cast<std::size_t>( m_seed.size() ) );
}

SigningIdentity SigningIdentity::fromE2EIdentity( const E2EIdentityKeyExchange& e2e_identity, bool* ok )
{
  if( ok )
    *ok = false;

  SigningIdentity identity;
  QByteArray seed;
  QByteArray public_key;
  if( !Ed25519Utils::deriveSeed( e2e_identity.rootSecret(), seed ) )
  {
    qCWarning( lcNetwork ) << "SigningIdentity: unable to derive the signing seed from the E2E identity";
    return identity;
  }
  if( !Ed25519Utils::publicKeyFromSeed( seed, public_key ) )
  {
    OPENSSL_cleanse( seed.data(), static_cast<std::size_t>( seed.size() ) );
    qCWarning( lcNetwork ) << "SigningIdentity: unable to compute the signing public key";
    return identity;
  }

  identity.m_seed = std::move( seed );
  identity.m_publicKey = std::move( public_key );
  if( ok )
    *ok = true;
  return identity;
}

SigningIdentity SigningIdentity::fresh( bool* ok )
{
  std::array<quint32, 8> words{}; // the 32-byte Ed25519 seed
  QRandomGenerator::system()->fillRange( words.data(), static_cast<qsizetype>( words.size() ) );
  QByteArray seed( reinterpret_cast<const char*>( words.data() ), static_cast<qsizetype>( sizeof( words ) ) );
  OPENSSL_cleanse( words.data(), sizeof( words ) );
  SigningIdentity identity = fromSeed( seed, ok );
  OPENSSL_cleanse( seed.data(), static_cast<std::size_t>( seed.size() ) );
  return identity;
}

SigningIdentity SigningIdentity::fromSeed( const QByteArray& seed, bool* ok )
{
  if( ok )
    *ok = false;

  SigningIdentity identity;
  QByteArray public_key;
  if( seed.size() != 32 || !Ed25519Utils::publicKeyFromSeed( seed, public_key ) )
  {
    qCWarning( lcNetwork ) << "SigningIdentity: unable to compute a public key from a seed of" << seed.size() << "bytes";
    return identity;
  }

  identity.m_seed = QByteArray( seed.constData(), seed.size() ); // a copy of its own, wiped with this identity
  identity.m_publicKey = std::move( public_key );
  if( ok )
    *ok = true;
  return identity;
}

bool SigningIdentity::signLabelled( const QByteArray& signed_bytes, QByteArray& out_signature ) const
{
  if( !isValid() )
  {
    qCWarning( lcNetwork ) << "SigningIdentity: asked to sign without a signing key";
    return false;
  }
  return Ed25519Utils::sign( m_seed, signed_bytes, out_signature );
}

bool SigningIdentity::verifyLabelled( const QByteArray& public_key, const QByteArray& signed_bytes, const QByteArray& signature )
{
  return Ed25519Utils::verify( public_key, signed_bytes, signature );
}
