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

#include "X25519Utils.h"
#include "Log.h"

#include <openssl/evp.h>

namespace
{

constexpr std::size_t c_x25519_key_size = 32;

/** RAII wrapper around EVP_PKEY, so every early return stays leak free -- same shape as ConnectionSocketKeyExchange's own private PKey. */
class PKey
{
public:
  PKey() noexcept : mp_key( nullptr ) {}
  explicit PKey( EVP_PKEY* key ) noexcept : mp_key( key ) {}
  ~PKey() { EVP_PKEY_free( mp_key ); }

  PKey( const PKey& ) = delete;
  PKey& operator=( const PKey& ) = delete;

  [[nodiscard]] EVP_PKEY* get() const noexcept { return mp_key; }
  [[nodiscard]] bool isValid() const noexcept { return mp_key != nullptr; }

private:
  EVP_PKEY* mp_key;
};

} // anonymous namespace

namespace X25519Utils
{

bool generateKeypair( Keypair& out_keypair )
{
  EVP_PKEY_CTX* pctx = EVP_PKEY_CTX_new_id( EVP_PKEY_X25519, nullptr );
  if( pctx == nullptr )
  {
    qCWarning( lcNetwork ) << "X25519Utils: unable to allocate X25519 key generation context";
    return false;
  }

  EVP_PKEY* generated = nullptr;
  const bool keygen_ok = EVP_PKEY_keygen_init( pctx ) == 1 &&
                         EVP_PKEY_keygen( pctx, &generated ) == 1;
  EVP_PKEY_CTX_free( pctx );

  if( !keygen_ok || generated == nullptr )
  {
    qCWarning( lcNetwork ) << "X25519Utils: X25519 key pair generation failed";
    return false;
  }

  PKey pkey( generated );

  QByteArray public_key( static_cast<int>( c_x25519_key_size ), Qt::Uninitialized );
  std::size_t public_key_size = c_x25519_key_size;
  QByteArray private_key( static_cast<int>( c_x25519_key_size ), Qt::Uninitialized );
  std::size_t private_key_size = c_x25519_key_size;

  if( EVP_PKEY_get_raw_public_key( pkey.get(),
                                   reinterpret_cast<unsigned char*>( public_key.data() ),
                                   &public_key_size ) != 1 ||
      public_key_size != c_x25519_key_size )
  {
    qCWarning( lcNetwork ) << "X25519Utils: unable to export X25519 public key";
    return false;
  }

  if( EVP_PKEY_get_raw_private_key( pkey.get(),
                                    reinterpret_cast<unsigned char*>( private_key.data() ),
                                    &private_key_size ) != 1 ||
      private_key_size != c_x25519_key_size )
  {
    qCWarning( lcNetwork ) << "X25519Utils: unable to export X25519 private key";
    return false;
  }

  out_keypair.publicKey = std::move( public_key );
  out_keypair.privateKey = std::move( private_key );
  return true;
}

bool publicKeyFromPrivateKey( const QByteArray& private_key, QByteArray& out_public_key )
{
  if( private_key.size() != static_cast<int>( c_x25519_key_size ) )
    return false;

  PKey pkey( EVP_PKEY_new_raw_private_key(
              EVP_PKEY_X25519, nullptr,
              reinterpret_cast<const unsigned char*>( private_key.constData() ),
              c_x25519_key_size ) );
  if( !pkey.isValid() )
  {
    qCWarning( lcNetwork ) << "X25519Utils: unable to import private key";
    return false;
  }

  QByteArray public_key( static_cast<int>( c_x25519_key_size ), Qt::Uninitialized );
  std::size_t public_key_size = c_x25519_key_size;
  if( EVP_PKEY_get_raw_public_key( pkey.get(), reinterpret_cast<unsigned char*>( public_key.data() ), &public_key_size ) != 1 ||
      public_key_size != c_x25519_key_size )
  {
    qCWarning( lcNetwork ) << "X25519Utils: unable to export X25519 public key";
    return false;
  }

  out_public_key = std::move( public_key );
  return true;
}

bool computeSharedSecret( const QByteArray& private_key, const QByteArray& peer_public_key, QByteArray& out_raw_secret )
{
  if( private_key.size() != static_cast<int>( c_x25519_key_size ) )
  {
    qCWarning( lcNetwork ) << "X25519Utils: private key has invalid size" << private_key.size();
    return false;
  }

  if( peer_public_key.size() != static_cast<int>( c_x25519_key_size ) )
  {
    qCWarning( lcNetwork ) << "X25519Utils: peer public key has invalid size" << peer_public_key.size();
    return false;
  }

  PKey pkey( EVP_PKEY_new_raw_private_key(
              EVP_PKEY_X25519, nullptr,
              reinterpret_cast<const unsigned char*>( private_key.constData() ),
              c_x25519_key_size ) );

  if( !pkey.isValid() )
  {
    qCWarning( lcNetwork ) << "X25519Utils: unable to import private key";
    return false;
  }

  PKey peer_key( EVP_PKEY_new_raw_public_key(
                  EVP_PKEY_X25519, nullptr,
                  reinterpret_cast<const unsigned char*>( peer_public_key.constData() ),
                  c_x25519_key_size ) );

  if( !peer_key.isValid() )
  {
    qCWarning( lcNetwork ) << "X25519Utils: unable to import peer public key";
    return false;
  }

  EVP_PKEY_CTX* dctx = EVP_PKEY_CTX_new( pkey.get(), nullptr );
  if( dctx == nullptr )
  {
    qCWarning( lcNetwork ) << "X25519Utils: unable to allocate key derivation context";
    return false;
  }

  QByteArray raw_secret;
  bool ok = false;

  if( EVP_PKEY_derive_init( dctx ) == 1 &&
      EVP_PKEY_derive_set_peer( dctx, peer_key.get() ) == 1 )
  {
    std::size_t secret_size = 0;
    if( EVP_PKEY_derive( dctx, nullptr, &secret_size ) == 1 && secret_size > 0 )
    {
      raw_secret.resize( static_cast<int>( secret_size ) );
      if( EVP_PKEY_derive( dctx, reinterpret_cast<unsigned char*>( raw_secret.data() ), &secret_size ) == 1 )
        ok = true;
    }
  }

  EVP_PKEY_CTX_free( dctx );

  if( !ok )
  {
    qCWarning( lcNetwork ) << "X25519Utils: X25519 shared secret derivation failed";
    return false;
  }

  out_raw_secret = std::move( raw_secret );
  return true;
}

} // namespace X25519Utils
