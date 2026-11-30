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


#include "AesGcm.h"

#include <openssl/evp.h>

#include <memory>

namespace
{

/** Every early return below stays leak free: the context is freed with the pointer. */
using CipherContext = std::unique_ptr<EVP_CIPHER_CTX, decltype( &EVP_CIPHER_CTX_free )>;

[[nodiscard]] CipherContext newCipherContext()
{
  return CipherContext( EVP_CIPHER_CTX_new(), &EVP_CIPHER_CTX_free );
}

} // anonymous namespace

namespace AesGcm
{

bool encrypt( const quint8* key, const quint8* nonce,
              const quint8* aad_data, int aad_size,
              const quint8* plaintext, qsizetype plaintext_size,
              quint8* ciphertext_out, quint8* tag_out )
{
  const CipherContext ctx = newCipherContext();
  if( !ctx )
  {
    return false;
  }

  if( EVP_EncryptInit_ex( ctx.get(), EVP_aes_256_gcm(), nullptr, nullptr, nullptr ) != 1 )
  {
    return false;
  }

  if( EVP_EncryptInit_ex( ctx.get(), nullptr, nullptr, key, nonce ) != 1 )
  {
    return false;
  }

  int out_len = 0;
  if( aad_size > 0 && EVP_EncryptUpdate( ctx.get(), nullptr, &out_len, aad_data, aad_size ) != 1 )
  {
    return false;
  }

  int written = 0;
  if( plaintext_size > 0 &&
      EVP_EncryptUpdate( ctx.get(), ciphertext_out, &out_len,
                         plaintext, static_cast<int>( plaintext_size ) ) != 1 )
  {
    return false;
  }
  written = out_len;

  if( EVP_EncryptFinal_ex( ctx.get(), ciphertext_out + written, &out_len ) != 1 )
  {
    return false;
  }

  if( EVP_CIPHER_CTX_ctrl( ctx.get(), EVP_CTRL_GCM_GET_TAG,
                           c_tagSize, tag_out ) != 1 )
  {
    return false;
  }

  return true;
}

bool decrypt( const quint8* key, const quint8* nonce,
              const quint8* aad_data, int aad_size,
              const quint8* ciphertext, qsizetype ciphertext_size,
              const quint8* tag, quint8* plaintext_out )
{
  const CipherContext ctx = newCipherContext();
  if( !ctx )
  {
    return false;
  }

  if( EVP_DecryptInit_ex( ctx.get(), EVP_aes_256_gcm(), nullptr, nullptr, nullptr ) != 1 )
  {
    return false;
  }

  if( EVP_DecryptInit_ex( ctx.get(), nullptr, nullptr, key, nonce ) != 1 )
  {
    return false;
  }

  int out_len = 0;
  if( aad_size > 0 && EVP_DecryptUpdate( ctx.get(), nullptr, &out_len, aad_data, aad_size ) != 1 )
  {
    return false;
  }

  int written = 0;
  if( ciphertext_size > 0 &&
      EVP_DecryptUpdate( ctx.get(), plaintext_out, &out_len,
                         ciphertext, static_cast<int>( ciphertext_size ) ) != 1 )
  {
    return false;
  }
  written = out_len;

  if( EVP_CIPHER_CTX_ctrl( ctx.get(), EVP_CTRL_GCM_SET_TAG,
                           c_tagSize,
                           const_cast<quint8*>( tag ) ) != 1 )
  {
    return false;
  }

  // EVP_DecryptFinal_ex returning success is what proves the tag matches:
  // OpenSSL itself performs the constant time comparison internally.
  return EVP_DecryptFinal_ex( ctx.get(), plaintext_out + written, &out_len ) == 1;
}

} // namespace AesGcm
