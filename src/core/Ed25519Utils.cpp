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

#include "Ed25519Utils.h"
#include "HkdfSha256.h"
#include "Log.h"
#include "SecretBytes.h"

#include <openssl/bn.h>
#include <openssl/evp.h>

#include <array>

#include <memory>

namespace
{

/** RAII wrapper around EVP_PKEY, so every early return stays leak free -- same shape as X25519Utils' own. */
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

using MdContext = std::unique_ptr<EVP_MD_CTX, decltype( &EVP_MD_CTX_free )>;
using BigNumber = std::unique_ptr<BIGNUM, decltype( &BN_free )>;
using BigNumberContext = std::unique_ptr<BN_CTX, decltype( &BN_CTX_free )>;

constexpr int c_x25519KeySize = 32;

/** The u-coordinates of small order on Curve25519 below the prime, little-endian: 0, 1, the two of order 8, and p - 1. */
const std::array<QByteArray, 5> c_smallOrderU = {
  QByteArray( 32, '\0' ),
  QByteArray::fromHex( "0100000000000000000000000000000000000000000000000000000000000000" ),
  QByteArray::fromHex( "e0eb7a7c3b41b8ae1656e3faf19fc46ada098deb9c32b1fd866205165f49b800" ),
  QByteArray::fromHex( "5f9c95bca3508c24b1d0b1559c83ef5b04445cc4581c8e86d8224eddd09f1157" ),
  QByteArray::fromHex( "ecffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff7f" ),
};

[[nodiscard]] const unsigned char* bytesOf( const QByteArray& data ) noexcept
{
  return reinterpret_cast<const unsigned char*>( data.constData() );
}

} // anonymous namespace

namespace Ed25519Utils
{

bool deriveSeed( const QByteArray& root_secret, QByteArray& out_seed )
{
  if( root_secret.size() != c_seedSize )
  {
    qCWarning( lcNetwork ) << "Ed25519Utils: the root secret has invalid size" << root_secret.size();
    return false;
  }

  // The info is the context without its NUL (Ed25519Utils.h).
  QByteArray seed;
  if( !HkdfSha256::derive( root_secret, QByteArray( c_derivationContext, sizeof( c_derivationContext ) - 1 ), c_seedSize, seed ) )
  {
    qCWarning( lcNetwork ) << "Ed25519Utils: HKDF derivation of the signing seed failed";
    return false;
  }

  out_seed = std::move( seed );
  return true;
}

bool publicKeyFromSeed( const QByteArray& seed, QByteArray& out_public_key )
{
  if( seed.size() != c_seedSize )
  {
    qCWarning( lcNetwork ) << "Ed25519Utils: seed has invalid size" << seed.size();
    return false;
  }

  PKey pkey( EVP_PKEY_new_raw_private_key( EVP_PKEY_ED25519, nullptr, bytesOf( seed ), static_cast<std::size_t>( c_seedSize ) ) );
  if( !pkey.isValid() )
  {
    qCWarning( lcNetwork ) << "Ed25519Utils: unable to import seed";
    return false;
  }

  QByteArray public_key( c_publicKeySize, Qt::Uninitialized );
  std::size_t public_key_size = static_cast<std::size_t>( c_publicKeySize );
  if( EVP_PKEY_get_raw_public_key( pkey.get(), reinterpret_cast<unsigned char*>( public_key.data() ), &public_key_size ) != 1 ||
      public_key_size != static_cast<std::size_t>( c_publicKeySize ) )
  {
    qCWarning( lcNetwork ) << "Ed25519Utils: unable to export Ed25519 public key";
    return false;
  }

  out_public_key = std::move( public_key );
  return true;
}

bool sign( const QByteArray& seed, const QByteArray& message, QByteArray& out_signature )
{
  if( seed.size() != c_seedSize )
  {
    qCWarning( lcNetwork ) << "Ed25519Utils: seed has invalid size" << seed.size();
    return false;
  }

  PKey pkey( EVP_PKEY_new_raw_private_key( EVP_PKEY_ED25519, nullptr, bytesOf( seed ), static_cast<std::size_t>( c_seedSize ) ) );
  if( !pkey.isValid() )
  {
    qCWarning( lcNetwork ) << "Ed25519Utils: unable to import seed";
    return false;
  }

  MdContext ctx( EVP_MD_CTX_new(), &EVP_MD_CTX_free );
  // No digest: Ed25519 hashes internally and is one-shot only (EVP_DigestSign, never Update/Final).
  if( !ctx || EVP_DigestSignInit( ctx.get(), nullptr, nullptr, nullptr, pkey.get() ) != 1 )
  {
    qCWarning( lcNetwork ) << "Ed25519Utils: unable to initialize Ed25519 signing";
    return false;
  }

  QByteArray signature( c_signatureSize, Qt::Uninitialized );
  std::size_t signature_size = static_cast<std::size_t>( c_signatureSize );
  if( EVP_DigestSign( ctx.get(), reinterpret_cast<unsigned char*>( signature.data() ), &signature_size,
                      bytesOf( message ), static_cast<std::size_t>( message.size() ) ) != 1 ||
      signature_size != static_cast<std::size_t>( c_signatureSize ) )
  {
    qCWarning( lcNetwork ) << "Ed25519Utils: Ed25519 signing failed";
    return false;
  }

  out_signature = std::move( signature );
  return true;
}

bool verify( const QByteArray& public_key, const QByteArray& message, const QByteArray& signature )
{
  if( public_key.size() != c_publicKeySize || signature.size() != c_signatureSize )
    return false;

  PKey pkey( EVP_PKEY_new_raw_public_key( EVP_PKEY_ED25519, nullptr, bytesOf( public_key ), static_cast<std::size_t>( c_publicKeySize ) ) );
  if( !pkey.isValid() )
  {
    qCWarning( lcNetwork ) << "Ed25519Utils: unable to import Ed25519 public key";
    return false;
  }

  MdContext ctx( EVP_MD_CTX_new(), &EVP_MD_CTX_free );
  if( !ctx || EVP_DigestVerifyInit( ctx.get(), nullptr, nullptr, nullptr, pkey.get() ) != 1 )
  {
    qCWarning( lcNetwork ) << "Ed25519Utils: unable to initialize Ed25519 verification";
    return false;
  }

  return EVP_DigestVerify( ctx.get(), bytesOf( signature ), static_cast<std::size_t>( c_signatureSize ),
                           bytesOf( message ), static_cast<std::size_t>( message.size() ) ) == 1;
}

bool x25519PrivateKeyFromSeed( const QByteArray& seed, QByteArray& out_private_key )
{
  if( seed.size() != c_seedSize )
  {
    qCWarning( lcNetwork ) << "Ed25519Utils: seed has invalid size" << seed.size();
    return false;
  }
  std::array<unsigned char, 64> digest{};
  unsigned int digest_size = 0;
  // Its first half is the E2E private key: cleansed before either return.
  if( EVP_Digest( bytesOf( seed ), static_cast<std::size_t>( seed.size() ), digest.data(), &digest_size, EVP_sha512(), nullptr ) != 1 || digest_size != digest.size() )
  {
    SecretBytes::wipe( digest.data(), digest.size() );
    qCWarning( lcNetwork ) << "Ed25519Utils: SHA-512 of the seed failed";
    return false;
  }
  out_private_key = QByteArray( reinterpret_cast<const char*>( digest.data() ), c_x25519KeySize );
  SecretBytes::wipe( digest.data(), digest.size() );
  return true;
}

bool x25519PublicKeyFromPublicKey( const QByteArray& public_key, QByteArray& out_x25519_public_key )
{
  if( public_key.size() != c_publicKeySize )
    return false;

  // y is the encoding without its top bit, the sign of x, which the conversion does not need.
  QByteArray y_bytes = public_key;
  y_bytes[ c_publicKeySize - 1 ] = static_cast<char>( static_cast<unsigned char>( y_bytes[ c_publicKeySize - 1 ] ) & 0x7f );

  const BigNumberContext context( BN_CTX_new(), &BN_CTX_free );
  BigNumber prime( BN_new(), &BN_free );
  BigNumber y( BN_lebin2bn( bytesOf( y_bytes ), c_publicKeySize, nullptr ), &BN_free );
  BigNumber one( BN_new(), &BN_free );
  BigNumber numerator( BN_new(), &BN_free );
  BigNumber denominator( BN_new(), &BN_free );
  BigNumber u( BN_new(), &BN_free );
  if( !context || !prime || !y || !one || !numerator || !denominator || !u )
    return false;
  if( BN_set_bit( prime.get(), 255 ) != 1 || BN_sub_word( prime.get(), 19 ) != 1 || BN_one( one.get() ) != 1 )
    return false;
  if( BN_cmp( y.get(), prime.get() ) >= 0 )
    return false;
  if( BN_mod_add( numerator.get(), one.get(), y.get(), prime.get(), context.get() ) != 1
      || BN_mod_sub( denominator.get(), one.get(), y.get(), prime.get(), context.get() ) != 1 || BN_is_zero( denominator.get() ) )
    return false;
  BigNumber inverse( BN_mod_inverse( nullptr, denominator.get(), prime.get(), context.get() ), &BN_free );
  if( !inverse || BN_mod_mul( u.get(), numerator.get(), inverse.get(), prime.get(), context.get() ) != 1 )
    return false;

  QByteArray u_bytes( c_x25519KeySize, Qt::Uninitialized );
  if( BN_bn2lebinpad( u.get(), reinterpret_cast<unsigned char*>( u_bytes.data() ), c_x25519KeySize ) != c_x25519KeySize )
    return false;
  for( const QByteArray& small_order : c_smallOrderU )
  {
    if( u_bytes == small_order )
      return false;
  }
  out_x25519_public_key = std::move( u_bytes );
  return true;
}

bool isIdentityPair( const QByteArray& e2e_public_key, const QByteArray& signing_public_key )
{
  QByteArray converted;
  return e2e_public_key.size() == c_x25519KeySize && x25519PublicKeyFromPublicKey( signing_public_key, converted ) && converted == e2e_public_key;
}

} // namespace Ed25519Utils
