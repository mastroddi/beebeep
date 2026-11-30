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


#include "NetworkPasswordKeys.h"
#include "HkdfSha256.h"
#include "Argon2id.h"
#include "SecretBytes.h"


namespace
{

/** Wire constants: every node of a group must derive the same keys from the same password, so these never change -- a new derivation is a new salt string. */
constexpr char c_salt[] = "beebeep-network-key-v2";

/**
 * Argon2id's parameters: RFC 9106's second recommended set, as beebeep.secrets.
 *
 * **Deliberately frozen with the desktop wire**: they are part of the key,
 * so changing one changes every network's keys -- a new salt string, never
 * a new value under the old one.
 */
constexpr quint32 c_argon2TimeCost = 3;
constexpr quint32 c_argon2MemoryKib = 64 * 1024;
constexpr quint32 c_argon2Lanes = 4;

/** The HKDF labels, each bound with its terminating NUL (passed with sizeof), like the link's own labels. */
constexpr char c_datagramLabel[] = "beebeep-discovery-key-v2";
constexpr char c_helloLabel[] = "beebeep-hello-key-v1";

} // anonymous namespace

NetworkPasswordKeys::~NetworkPasswordKeys()
{
  wipe();
}

NetworkPasswordKeys& NetworkPasswordKeys::operator=( const NetworkPasswordKeys& other )
{
  if( this != &other )
  {
    wipe();
    m_datagramKey = other.m_datagramKey;
    m_helloKey = other.m_helloKey;
  }
  return *this;
}

void NetworkPasswordKeys::wipe() noexcept
{
  if( m_datagramKey.isDetached() )
    SecretBytes::wipe( m_datagramKey );
  if( m_helloKey.isDetached() )
    SecretBytes::wipe( m_helloKey );
}

NetworkPasswordKeys NetworkPasswordKeys::fromPassword( const QByteArray& password, bool* ok, Argon2id::Failure* failure )
{
  Argon2id::Failure derive_failure = Argon2id::Failure::Other;
  QByteArray master = deriveMasterKey( password, &derive_failure );
  bool keys_ok = false;
  const NetworkPasswordKeys keys = fromMasterKey( master, &keys_ok );
  SecretBytes::wipe( master );
  if( ok != nullptr )
    *ok = keys_ok;
  if( failure != nullptr )
    *failure = keys_ok ? Argon2id::Failure::None : derive_failure == Argon2id::Failure::OutOfMemory ? Argon2id::Failure::OutOfMemory : Argon2id::Failure::Other;
  return keys;
}

QByteArray NetworkPasswordKeys::deriveMasterKey( const QByteArray& password, Argon2id::Failure* failure )
{
  if( failure != nullptr )
    *failure = Argon2id::Failure::Other;
  if( password.isEmpty() )
    return QByteArray();

  QByteArray master( c_keySize, Qt::Uninitialized );
  if( !Argon2id::derive( password, QByteArrayView( c_salt, sizeof( c_salt ) - 1 ), c_argon2TimeCost, c_argon2MemoryKib, c_argon2Lanes,
                         reinterpret_cast<quint8*>( master.data() ), c_keySize, {}, {}, failure ) )
  {
    SecretBytes::wipe( master );
    return QByteArray();
  }
  return master;
}

NetworkPasswordKeys NetworkPasswordKeys::fromMasterKey( const QByteArray& master_key, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  NetworkPasswordKeys keys;
  if( master_key.size() != c_keySize )
    return keys;

  QByteArray datagram_key;
  QByteArray hello_key;
  const bool derived = HkdfSha256::derive( master_key, QByteArray( c_datagramLabel, sizeof( c_datagramLabel ) ), c_keySize, datagram_key )
                    && HkdfSha256::derive( master_key, QByteArray( c_helloLabel, sizeof( c_helloLabel ) ), c_keySize, hello_key );
  if( !derived )
  {
    SecretBytes::wipe( datagram_key );
    SecretBytes::wipe( hello_key );
    return keys;
  }

  keys.m_datagramKey = datagram_key;
  keys.m_helloKey = hello_key;
  if( ok != nullptr )
    *ok = true;
  return keys;
}
