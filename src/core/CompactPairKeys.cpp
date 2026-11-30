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


#include "CompactPairKeys.h"
#include "E2EIdentityKeyExchange.h"
#include "HkdfSha256.h"

#include <QMessageAuthenticationCode>

#include <openssl/crypto.h>

namespace
{

/** HKDF infos: fixed for ever, a changed one is a new version of the format. */
constexpr char c_sealInfo[] = "beebeep-compact-seal-v1";
constexpr char c_tagInfo[] = "beebeep-compact-tag-v1";
constexpr char c_uuidInfo[] = "beebeep-compact-uuid-v1";

constexpr int c_keySize = 32;

void wipe( QByteArray& bytes )
{
  if( !bytes.isEmpty() )
    OPENSSL_cleanse( bytes.data(), static_cast<std::size_t>( bytes.size() ) );
}

[[nodiscard]] QByteArray orderedMac( const QByteArray& tag_key, const QByteArray& sender_key, const QByteArray& recipient_key, const QByteArray& data )
{
  if( tag_key.isEmpty() )
    return QByteArray();
  QMessageAuthenticationCode mac( QCryptographicHash::Sha256, tag_key );
  mac.addData( sender_key );
  mac.addData( recipient_key );
  mac.addData( data );
  return mac.result();
}

} // anonymous namespace

CompactPairKeys::~CompactPairKeys()
{
  wipe( m_sealKey );
  wipe( m_tagKey );
  wipe( m_uuidKey );
}

CompactPairKeys CompactPairKeys::derive( const E2EIdentityKeyExchange& local_identity, const QByteArray& peer_public_key, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  CompactPairKeys keys;
  QByteArray raw;
  if( !local_identity.computeRawSecretWith( peer_public_key, raw ) )
    return keys;

  QByteArray seal_key;
  QByteArray tag_key;
  QByteArray uuid_key;
  const bool derived = HkdfSha256::derive( raw, QByteArray( c_sealInfo ), c_keySize, seal_key )
                       && HkdfSha256::derive( raw, QByteArray( c_tagInfo ), c_keySize, tag_key )
                       && HkdfSha256::derive( raw, QByteArray( c_uuidInfo ), c_keySize, uuid_key );
  wipe( raw );
  if( !derived )
  {
    wipe( seal_key );
    wipe( tag_key );
    wipe( uuid_key );
    return keys;
  }

  keys.m_localPublicKey = local_identity.publicKey();
  keys.m_peerPublicKey = peer_public_key;
  keys.m_sealKey = std::move( seal_key );
  keys.m_tagKey = std::move( tag_key );
  keys.m_uuidKey = std::move( uuid_key );
  if( ok != nullptr )
    *ok = true;
  return keys;
}

QByteArray CompactPairKeys::macFromLocal( const QByteArray& data ) const
{
  return orderedMac( m_tagKey, m_localPublicKey, m_peerPublicKey, data );
}

QByteArray CompactPairKeys::macFromPeer( const QByteArray& data ) const
{
  return orderedMac( m_tagKey, m_peerPublicKey, m_localPublicKey, data );
}
