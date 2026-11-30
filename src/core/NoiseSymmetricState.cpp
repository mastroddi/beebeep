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


#include "NoiseSymmetricState.h"
#include "SecretBytes.h"

#include <QCryptographicHash>
#include <QMessageAuthenticationCode>

namespace
{

[[nodiscard]] QByteArray hmacSha256( const QByteArray& key, const QByteArray& data )
{
  return QMessageAuthenticationCode::hash( data, key, QCryptographicHash::Sha256 );
}

/** @brief Noise's HKDF with two outputs (section 4.3), every intermediate wiped. */
void hkdf2( const QByteArray& chaining_key, const QByteArray& input_key_material, QByteArray& output1, QByteArray& output2 )
{
  QByteArray temp_key = hmacSha256( chaining_key, input_key_material );
  output1 = hmacSha256( temp_key, QByteArray( 1, '\x01' ) );
  QByteArray second_input = output1;
  second_input.append( '\x02' );
  output2 = hmacSha256( temp_key, second_input );
  SecretBytes::wipe( second_input );
  SecretBytes::wipe( temp_key );
}

} // anonymous namespace

NoiseSymmetricState::~NoiseSymmetricState()
{
  clear();
}

void NoiseSymmetricState::initialize( const QByteArray& protocol_name )
{
  clear();
  if( protocol_name.size() <= c_hashSize )
    m_hash = protocol_name.leftJustified( c_hashSize, '\0' );
  else
    m_hash = QCryptographicHash::hash( protocol_name, QCryptographicHash::Sha256 );
  m_chainingKey = m_hash;
}

void NoiseSymmetricState::mixKey( const QByteArray& input_key_material )
{
  QByteArray chaining_key;
  QByteArray temp_key;
  hkdf2( m_chainingKey, input_key_material, chaining_key, temp_key );
  SecretBytes::wipe( m_chainingKey );
  m_chainingKey = chaining_key;
  SecretBytes::wipe( chaining_key );
  m_cipher.initializeKey( temp_key ); // HASHLEN equals the key size: no truncation
  SecretBytes::wipe( temp_key );
}

void NoiseSymmetricState::mixHash( const QByteArray& data )
{
  QCryptographicHash hash( QCryptographicHash::Sha256 );
  hash.addData( m_hash );
  hash.addData( data );
  m_hash = hash.result();
}

QByteArray NoiseSymmetricState::encryptAndHash( const QByteArray& plaintext, bool* ok )
{
  bool encrypted = false;
  const QByteArray ciphertext = m_cipher.encryptWithAd( m_hash, plaintext, &encrypted );
  if( encrypted )
    mixHash( ciphertext );
  if( ok != nullptr )
    *ok = encrypted;
  return ciphertext;
}

QByteArray NoiseSymmetricState::decryptAndHash( const QByteArray& ciphertext, bool* ok )
{
  bool opened = false;
  const QByteArray plaintext = m_cipher.decryptWithAd( m_hash, ciphertext, &opened );
  if( opened )
    mixHash( ciphertext );
  if( ok != nullptr )
    *ok = opened;
  return plaintext;
}

void NoiseSymmetricState::split( QByteArray& initiator_to_responder, QByteArray& responder_to_initiator )
{
  hkdf2( m_chainingKey, QByteArray(), initiator_to_responder, responder_to_initiator );
  SecretBytes::wipe( m_chainingKey );
  m_chainingKey.clear();
  m_cipher.initializeKey( QByteArray() );
}

void NoiseSymmetricState::clear()
{
  SecretBytes::wipe( m_chainingKey );
  m_chainingKey.clear();
  m_hash.clear();
  m_cipher.initializeKey( QByteArray() );
}
