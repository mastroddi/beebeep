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


#include "ConnectionSocketKeyExchange.h"
#include "HkdfSha256.h"
#include "LinkStaticKeyInterface.h"
#include "Log.h"
#include "SecretBytes.h"
#include "X25519Utils.h"

#include <QCryptographicHash>
#include <QtEndian>


namespace
{

constexpr int c_derivedKeySize = 32;
constexpr int c_x25519KeySize = 32;

void addLengthPrefixed( QCryptographicHash& hash, const QByteArray& bytes )
{
  char length[ sizeof( quint32 ) ];
  qToBigEndian( static_cast<quint32>( bytes.size() ), length );
  hash.addData( QByteArrayView( length, static_cast<qsizetype>( sizeof( length ) ) ) );
  hash.addData( bytes );
}

/** @brief HKDF-SHA256 of the session key under label (its NUL counted in label_size), into key. */
bool deriveFromSessionKey( const QByteArray& session_key, const char* label, std::size_t label_size, QByteArray& key )
{
  return HkdfSha256::derive( session_key, QByteArray( label, static_cast<qsizetype>( label_size ) ), c_derivedKeySize, key );
}

} // anonymous namespace

struct ConnectionSocketKeyExchange::Impl
{
  QByteArray privateKey; // raw 32 bytes, empty until create() succeeds
};

ConnectionSocketKeyExchange::ConnectionSocketKeyExchange()
 : mp_impl( new Impl() )
{
}

ConnectionSocketKeyExchange::~ConnectionSocketKeyExchange()
{
  reset();
  delete mp_impl;
}

void ConnectionSocketKeyExchange::create()
{
  reset();

  X25519Utils::Keypair keypair;
  if( !X25519Utils::generateKeypair( keypair ) )
  {
    qCWarning( lcNetwork ) << "ConnectionSocketKeyExchange: X25519 key pair generation failed";
    return;
  }

  mp_impl->privateKey = std::move( keypair.privateKey );
  m_publicKey = std::move( keypair.publicKey );
}

bool ConnectionSocketKeyExchange::createFrom( const QByteArray& private_key, const QByteArray& public_key )
{
  reset();
  if( private_key.size() != c_x25519KeySize || public_key.size() != c_x25519KeySize )
    return false;

  mp_impl->privateKey = private_key;
  m_publicKey = public_key;
  return true;
}

bool ConnectionSocketKeyExchange::generateSessionKey( Role role, const LinkStaticKeyInterface& static_key,
                                                      const QByteArray& peer_ephemeral_key, const QByteArray& peer_static_key,
                                                      const QByteArray& local_hello, const QByteArray& peer_hello )
{
  wipeDerivedKeys();

  if( mp_impl->privateKey.isEmpty() )
  {
    qCWarning( lcNetwork ) << "ConnectionSocketKeyExchange: generateSessionKey() called before create()";
    return false;
  }

  // ee, then the dialer's ephemeral with the acceptor's static (es), then
  // the dialer's static with the acceptor's ephemeral (se): each side
  // reaches the same three values with the private halves it holds.
  QByteArray ee;
  QByteArray es;
  QByteArray se;
  bool ok = X25519Utils::computeSharedSecret( mp_impl->privateKey, peer_ephemeral_key, ee );
  if( role == Role::Dialer )
  {
    ok = ok && X25519Utils::computeSharedSecret( mp_impl->privateKey, peer_static_key, es );
    ok = ok && static_key.computeRawSecret( peer_ephemeral_key, se );
  }
  else
  {
    ok = ok && static_key.computeRawSecret( peer_ephemeral_key, es );
    ok = ok && X25519Utils::computeSharedSecret( mp_impl->privateKey, peer_static_key, se );
  }

  // Appended into one buffer reserved up front: `ee + es + se` would leave
  // an unwiped temporary holding ee || es on the heap.
  QByteArray ikm;
  if( ok )
  {
    ikm.reserve( ee.size() + es.size() + se.size() );
    ikm.append( ee );
    ikm.append( es );
    ikm.append( se );
  }
  SecretBytes::wipe( ee );
  SecretBytes::wipe( es );
  SecretBytes::wipe( se );
  if( !ok )
    return false;

  // The transcript, always in the dialer's order. The label keeps its NUL
  // (sizeof), so no label is a prefix of another.
  QCryptographicHash transcript( QCryptographicHash::Sha256 );
  addLengthPrefixed( transcript, role == Role::Dialer ? local_hello : peer_hello );
  addLengthPrefixed( transcript, role == Role::Dialer ? peer_hello : local_hello );
  QByteArray info( c_sessionKeyLabel, static_cast<qsizetype>( sizeof( c_sessionKeyLabel ) ) );
  info += transcript.result();

  QByteArray session_key;
  ok = HkdfSha256::derive( ikm, info, c_derivedKeySize, session_key );
  SecretBytes::wipe( ikm );
  if( !ok )
    return false;

  // Each key under its own label, the session key wiped once all three are made.
  ok = deriveFromSessionKey( session_key, c_linkConfirmationKeyLabel, sizeof( c_linkConfirmationKeyLabel ), m_linkConfirmationKey )
       && deriveFromSessionKey( session_key, c_dialerToAcceptorKeyLabel, sizeof( c_dialerToAcceptorKeyLabel ), m_dialerToAcceptorKey )
       && deriveFromSessionKey( session_key, c_acceptorToDialerKeyLabel, sizeof( c_acceptorToDialerKeyLabel ), m_acceptorToDialerKey );
  SecretBytes::wipe( session_key );
  if( !ok )
    wipeDerivedKeys();
  return ok;
}

void ConnectionSocketKeyExchange::wipeDerivedKeys() noexcept
{
  SecretBytes::wipe( m_dialerToAcceptorKey );
  SecretBytes::wipe( m_acceptorToDialerKey );
  SecretBytes::wipe( m_linkConfirmationKey );
  m_dialerToAcceptorKey.clear();
  m_acceptorToDialerKey.clear();
  m_linkConfirmationKey.clear();
}

void ConnectionSocketKeyExchange::reset()
{
  SecretBytes::wipe( mp_impl->privateKey );
  mp_impl->privateKey.clear();

  SecretBytes::wipe( m_publicKey );
  m_publicKey.clear();
  wipeDerivedKeys();
}
