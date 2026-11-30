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

#include "LegacyCipher.h"
#include "vendor/Rijndael.h"

#include <openssl/crypto.h>

#include <cctype>
#include <cstring>

namespace
{

/**
 * @brief Decodes the hex cipher key into len_out_string key bytes -- the old `Protocol::hexToUnsignedChar()`, logic unchanged.
 *
 * **Deliberately not QByteArray::fromHex()**: on a key that is short or
 * contains a non-hex character the two differ (this one zero-fills and
 * skips), and the old peer derives its key with exactly this function.
 * hex_byte_array's own terminating NUL is what stops the scan.
 */
void hexToUnsignedChar( const QByteArray& hex_byte_array, unsigned char* out_string, unsigned int len_out_string )
{
  // Thanks to Christophe David
  const char* hex_string = hex_byte_array.constData();
  unsigned int i = 0;
  unsigned int j = 0;
  bool msb = true;
  while( j < len_out_string )
  {
    if( hex_string[ i ] >= '0' && hex_string[ i ] <= '9' )
    {
      if( msb )
      {
        out_string[ j ] = static_cast<unsigned char>( int( hex_string[ i++ ] - '0' ) * 16 );
        msb = false;
      }
      else
      {
        out_string[ j++ ] |= int( hex_string[ i++ ] - '0' );
        msb = true;
      }
    }
    else if( toupper( hex_string[ i ] ) >= 'A' && toupper( hex_string[ i ] ) <= 'F' )
    {
      if( msb )
      {
        out_string[ j ] = static_cast<unsigned char>( ( int( toupper( hex_string[ i++ ] ) - 'A' ) + 10 ) * 16 );
        msb = false;
      }
      else
      {
        out_string[ j++ ] |= ( int( toupper( hex_string[ i++ ] ) - 'A' ) + 10 );
        msb = true;
      }
    }
    else
    {
      // whatever it is and aspecially a '\x00'
      if( i < strlen( hex_string ) )
        i++;

      if( msb ) // lsb can not be decoded, we keep it to 0 else we fill data with 0
        out_string[ j++ ] = 0;
      else
        msb = true;
    }
  }
}

} // namespace

LegacyCipher::LegacyCipher()
{
  const std::array<unsigned char, KEYLENGTH( c_keyBits )> zero_key {};
  setupKey( zero_key.data() );
}

LegacyCipher::LegacyCipher( const QByteArray& cipher_key )
{
  std::array<unsigned char, KEYLENGTH( c_keyBits )> key {};
  if( !cipher_key.isEmpty() )
  {
    hexToUnsignedChar( cipher_key, key.data(), static_cast<unsigned int>( key.size() ) );
    m_isSessionCipher = true;
  }
  setupKey( key.data() );
  OPENSSL_cleanse( key.data(), key.size() );
}

void LegacyCipher::setupKey( const unsigned char* key )
{
  static_assert( c_roundKeysLength == RKLENGTH( c_keyBits ) );

  m_encryptRounds = LegacyRijndael::rijndaelSetupEncrypt( m_encryptKeys.data(), key, c_keyBits );
  m_decryptRounds = LegacyRijndael::rijndaelSetupDecrypt( m_decryptKeys.data(), key, c_keyBits );
}

LegacyCipher::~LegacyCipher()
{
  OPENSSL_cleanse( m_encryptKeys.data(), sizeof( m_encryptKeys ) );
  OPENSSL_cleanse( m_decryptKeys.data(), sizeof( m_decryptKeys ) );
}

QByteArray LegacyCipher::encrypt( const QByteArray& plain_text ) const
{
  if( plain_text.isEmpty() )
    return QByteArray();

  QByteArray encrypted_byte_array;
  encrypted_byte_array.reserve( plain_text.size() );
  unsigned char ciphertext[ c_blockSize ];
  qsizetype offset = 0;
  for( ; offset + c_blockSize <= plain_text.size(); offset += c_blockSize )
  {
    LegacyRijndael::rijndaelEncrypt( m_encryptKeys.data(), m_encryptRounds, reinterpret_cast<const unsigned char*>( plain_text.constData() + offset ), ciphertext );
    encrypted_byte_array.append( reinterpret_cast<const char*>( ciphertext ), c_blockSize );
  }
  // A trailing partial block goes out in clear, as in the old code.
  encrypted_byte_array.append( plain_text.constData() + offset, plain_text.size() - offset );
  return encrypted_byte_array;
}

QByteArray LegacyCipher::decrypt( const QByteArray& cipher_text ) const
{
  if( cipher_text.isEmpty() )
    return QByteArray();

  QByteArray decrypted_byte_array;
  decrypted_byte_array.reserve( cipher_text.size() );
  unsigned char plaintext[ c_blockSize ];
  qsizetype offset = 0;
  for( ; offset + c_blockSize <= cipher_text.size(); offset += c_blockSize )
  {
    LegacyRijndael::rijndaelDecrypt( m_decryptKeys.data(), m_decryptRounds, reinterpret_cast<const unsigned char*>( cipher_text.constData() + offset ), plaintext );
    decrypted_byte_array.append( reinterpret_cast<const char*>( plaintext ), c_blockSize );
  }
  decrypted_byte_array.append( cipher_text.constData() + offset, cipher_text.size() - offset );
  return decrypted_byte_array;
}
