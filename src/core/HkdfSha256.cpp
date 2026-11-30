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


#include "HkdfSha256.h"
#include "Log.h"

#include <openssl/core_names.h>
#include <openssl/crypto.h>
#include <openssl/kdf.h>
#include <openssl/params.h>

#include <memory>

namespace
{

constexpr char c_digest[] = "SHA256";
constexpr int c_maxLength = 255 * 32; // RFC 5869 2.3: L <= 255 * HashLen

using KdfContext = std::unique_ptr<EVP_KDF_CTX, decltype( &EVP_KDF_CTX_free )>;

} // anonymous namespace

namespace HkdfSha256
{

bool derive( const QByteArray& ikm, const QByteArray& info, int length, QByteArray& out_key )
{
  if( ikm.isEmpty() )
  {
    qCWarning( lcNetwork ) << "HkdfSha256: empty input keying material";
    return false;
  }

  if( length < 1 || length > c_maxLength )
  {
    qCWarning( lcNetwork ) << "HkdfSha256: invalid output length" << length;
    return false;
  }

  EVP_KDF* kdf = EVP_KDF_fetch( nullptr, "HKDF", nullptr );
  if( kdf == nullptr )
  {
    qCWarning( lcNetwork ) << "HkdfSha256: HKDF is not available in this OpenSSL";
    return false;
  }
  KdfContext kctx( EVP_KDF_CTX_new( kdf ), &EVP_KDF_CTX_free );
  EVP_KDF_free( kdf );
  if( !kctx )
  {
    qCWarning( lcNetwork ) << "HkdfSha256: unable to allocate HKDF context";
    return false;
  }

  // No OSSL_KDF_PARAM_SALT on purpose: RFC 5869 2.2's zero-length salt.
  const OSSL_PARAM params[] = {
    OSSL_PARAM_construct_utf8_string( OSSL_KDF_PARAM_DIGEST, const_cast<char*>( c_digest ), 0 ),
    OSSL_PARAM_construct_octet_string( OSSL_KDF_PARAM_KEY,
                                       const_cast<char*>( ikm.constData() ),
                                       static_cast<std::size_t>( ikm.size() ) ),
    OSSL_PARAM_construct_octet_string( OSSL_KDF_PARAM_INFO,
                                       const_cast<char*>( info.constData() ),
                                       static_cast<std::size_t>( info.size() ) ),
    OSSL_PARAM_construct_end()
  };

  QByteArray key( length, Qt::Uninitialized );
  if( EVP_KDF_derive( kctx.get(), reinterpret_cast<unsigned char*>( key.data() ),
                      static_cast<std::size_t>( length ), params ) != 1 )
  {
    OPENSSL_cleanse( key.data(), static_cast<std::size_t>( key.size() ) );
    qCWarning( lcNetwork ) << "HkdfSha256: derivation failed";
    return false;
  }

  out_key = std::move( key );
  return true;
}

} // namespace HkdfSha256
