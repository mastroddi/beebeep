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


#include "DiscoveryDatagramKey.h"
#include "HkdfSha256.h"
#include "NetworkPasswordKeys.h"
#include "SecretBytes.h"

#include <QRandomGenerator>


#include <cstring>

namespace
{

/** Wire constant: the per-datagram derivation's label, bound with its terminating NUL (passed with sizeof), as the Hello's. */
constexpr char c_datagramLabel[] = "beebeep-datagram-v1";

/** Key and nonce, drawn together from one HKDF. */
constexpr int c_datagramKeyMaterialSize = AesGcm::c_keySize + AesGcm::c_nonceSize;

static_assert( DiscoveryDatagramKey::c_saltSize % static_cast<int>( sizeof( quint32 ) ) == 0 );

/** The datagram's key || nonce, from the network's datagram key and the salt it carries; the caller wipes key_material whatever the result. */
bool deriveDatagramKey( const QByteArray& datagram_key, const char* salt, QByteArray& key_material )
{
  QByteArray info( c_datagramLabel, sizeof( c_datagramLabel ) );
  info.append( salt, DiscoveryDatagramKey::c_saltSize );
  return HkdfSha256::derive( datagram_key, info, c_datagramKeyMaterialSize, key_material );
}

} // anonymous namespace

DiscoveryDatagramKey::DiscoveryDatagramKey( const NetworkPasswordKeys& keys )
 : m_key( keys.datagramKey() )
{
}

DiscoveryDatagramKey::~DiscoveryDatagramKey()
{
  wipe();
}

DiscoveryDatagramKey& DiscoveryDatagramKey::operator=( const DiscoveryDatagramKey& other )
{
  if( this != &other )
  {
    wipe();
    m_key = other.m_key;
  }
  return *this;
}

void DiscoveryDatagramKey::wipe() noexcept
{
  if( !m_key.isEmpty() && m_key.isDetached() )
    SecretBytes::wipe( m_key );
}

QByteArray DiscoveryDatagramKey::seal( const QByteArray& aad, const QByteArray& plaintext ) const
{
  if( !isValid() )
    return {};

  QByteArray sealed( c_overhead + plaintext.size(), Qt::Uninitialized );
  {
    // Words filled apart and copied in: a QByteArray's bytes promise no
    // quint32 alignment. Public, nothing to wipe.
    quint32 salt_words[ c_saltSize / static_cast<int>( sizeof( quint32 ) ) ];
    QRandomGenerator::system()->fillRange( salt_words );
    std::memcpy( sealed.data(), salt_words, c_saltSize );
  }

  QByteArray key_material;
  if( !deriveDatagramKey( m_key, sealed.constData(), key_material ) )
  {
    SecretBytes::wipe( key_material );
    return {};
  }
  const QByteArray authenticated = aad + sealed.left( c_saltSize );
  quint8* const ciphertext = reinterpret_cast<quint8*>( sealed.data() ) + c_saltSize;
  quint8* const tag = ciphertext + plaintext.size();
  const quint8* const key = reinterpret_cast<const quint8*>( key_material.constData() );
  const bool ok = AesGcm::encrypt( key, key + AesGcm::c_keySize,
                                   reinterpret_cast<const quint8*>( authenticated.constData() ), static_cast<int>( authenticated.size() ),
                                   reinterpret_cast<const quint8*>( plaintext.constData() ), plaintext.size(),
                                   ciphertext, tag );
  SecretBytes::wipe( key_material );
  return ok ? sealed : QByteArray();
}

bool DiscoveryDatagramKey::open( const QByteArray& aad, const QByteArray& sealed, QByteArray& out_plaintext ) const
{
  if( !isValid() || sealed.size() < c_overhead )
    return false;

  QByteArray key_material;
  if( !deriveDatagramKey( m_key, sealed.constData(), key_material ) )
  {
    SecretBytes::wipe( key_material );
    return false;
  }
  const QByteArray authenticated = aad + sealed.left( c_saltSize );
  const quint8* const ciphertext = reinterpret_cast<const quint8*>( sealed.constData() ) + c_saltSize;
  const qsizetype ciphertext_size = sealed.size() - c_overhead;
  const quint8* const tag = ciphertext + ciphertext_size;
  const quint8* const key = reinterpret_cast<const quint8*>( key_material.constData() );

  QByteArray plaintext( ciphertext_size, Qt::Uninitialized );
  const bool ok = AesGcm::decrypt( key, key + AesGcm::c_keySize,
                                   reinterpret_cast<const quint8*>( authenticated.constData() ), static_cast<int>( authenticated.size() ),
                                   ciphertext, ciphertext_size, tag,
                                   reinterpret_cast<quint8*>( plaintext.data() ) );
  SecretBytes::wipe( key_material );
  if( !ok )
    return false;

  out_plaintext = plaintext;
  return true;
}
