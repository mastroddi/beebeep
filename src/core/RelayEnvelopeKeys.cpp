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
#include "RelayEnvelopeKeys.h"
#include "E2EIdentityKeyExchange.h"
#include "HkdfSha256.h"
#include "SecretBytes.h"


namespace
{

/** The HKDF label, its NUL kept so no label is a prefix of another: fixed for ever, a changed one is a new format. */
constexpr char c_envelopeKeyLabel[] = "beebeep-relay-envelope-v1";

constexpr int c_keySize = 32;

} // anonymous namespace

QByteArray RelayEnvelopeKeys::sealKeyTo( const E2EIdentityKeyExchange& local_identity, const QByteArray& recipient_public_key )
{
  return derive( local_identity, recipient_public_key, local_identity.publicKey(), recipient_public_key );
}

QByteArray RelayEnvelopeKeys::openKeyFrom( const E2EIdentityKeyExchange& local_identity, const QByteArray& origin_public_key )
{
  return derive( local_identity, origin_public_key, origin_public_key, local_identity.publicKey() );
}

QByteArray RelayEnvelopeKeys::derive( const E2EIdentityKeyExchange& local_identity, const QByteArray& peer_public_key,
                                      const QByteArray& sender_key, const QByteArray& recipient_key )
{
  QByteArray raw;
  if( !local_identity.computeRawSecretWith( peer_public_key, raw ) )
    return QByteArray();

  QByteArray info( c_envelopeKeyLabel, static_cast<qsizetype>( sizeof( c_envelopeKeyLabel ) ) );
  info += sender_key;
  info += recipient_key;
  QByteArray key;
  const bool derived = HkdfSha256::derive( raw, info, c_keySize, key );
  SecretBytes::wipe( raw );
  if( !derived )
  {
    SecretBytes::wipe( key );
    return QByteArray();
  }
  return key;
}
