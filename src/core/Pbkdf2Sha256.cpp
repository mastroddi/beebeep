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


#include "Pbkdf2Sha256.h"
#include "Log.h"

#include <openssl/crypto.h>
#include <openssl/evp.h>

namespace Pbkdf2Sha256
{

bool derive( QByteArrayView password, QByteArrayView salt, int iterations, quint8* out_key, int length )
{
  if( out_key == nullptr || length < 1 )
  {
    qCWarning( lcCore ) << "Pbkdf2Sha256: invalid output buffer or length" << length;
    return false;
  }

  if( password.isEmpty() || iterations < 1 )
  {
    qCWarning( lcCore ) << "Pbkdf2Sha256: empty password or invalid iteration count" << iterations;
    OPENSSL_cleanse( out_key, static_cast<std::size_t>( length ) );
    return false;
  }

  if( PKCS5_PBKDF2_HMAC( password.data(), static_cast<int>( password.size() ),
                         reinterpret_cast<const unsigned char*>( salt.data() ), static_cast<int>( salt.size() ),
                         iterations, EVP_sha256(), length, out_key ) != 1 )
  {
    OPENSSL_cleanse( out_key, static_cast<std::size_t>( length ) );
    qCWarning( lcCore ) << "Pbkdf2Sha256: derivation failed";
    return false;
  }

  return true;
}

} // namespace Pbkdf2Sha256
