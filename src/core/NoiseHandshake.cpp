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


#include "NoiseHandshake.h"
#include "AesGcm.h"
#include "LinkStaticKeyInterface.h"
#include "SecretBytes.h"
#include "X25519Utils.h"

namespace
{

constexpr char c_ikName[] = "Noise_IK_25519_AESGCM_SHA256";
constexpr char c_xxName[] = "Noise_XX_25519_AESGCM_SHA256";

} // anonymous namespace

NoiseHandshake::NoiseHandshake( NoisePattern pattern, bool is_initiator, const QByteArray& prologue, const LinkStaticKeyInterface& static_key,
                                const QByteArray& remote_static_key )
 : m_pattern( pattern ),
   m_isInitiator( is_initiator ),
   m_staticKey( static_key )
{
  if( pattern != NoisePattern::IK && pattern != NoisePattern::XX )
  {
    m_isFailed = true;
    return;
  }
  m_symmetric.initialize( protocolName( pattern ) );
  m_symmetric.mixHash( prologue );
  if( pattern == NoisePattern::IK )
  {
    // The pre-message "<- s": the responder's static key, known to the initiator.
    const QByteArray responder_static = is_initiator ? remote_static_key : static_key.publicKey();
    if( responder_static.size() != c_keySize )
    {
      fail();
      return;
    }
    if( is_initiator )
      m_remoteStatic = remote_static_key;
    m_symmetric.mixHash( responder_static );
  }
}

NoiseHandshake::~NoiseHandshake()
{
  wipeEphemeral();
  m_symmetric.clear();
}

QByteArray NoiseHandshake::protocolName( NoisePattern pattern )
{
  return QByteArray( pattern == NoisePattern::IK ? c_ikName : c_xxName );
}

bool NoiseHandshake::setEphemeralForTesting( const QByteArray& private_key, const QByteArray& public_key )
{
  if( m_isFailed || m_nextMessage != 1 || !m_ephemeralPrivate.isEmpty() || private_key.size() != c_keySize || public_key.size() != c_keySize )
    return false;
  m_ephemeralPrivate = private_key;
  m_ephemeralPublic = public_key;
  return true;
}

int NoiseHandshake::messageCount() const noexcept
{
  return m_pattern == NoisePattern::IK ? 2 : 3;
}

bool NoiseHandshake::initiatorWrites( int message_index ) const noexcept
{
  return message_index % 2 == 1;
}

bool NoiseHandshake::isMyTurn() const noexcept
{
  return !m_isFailed && m_nextMessage <= messageCount() && initiatorWrites( m_nextMessage ) == m_isInitiator;
}

QList<NoiseHandshake::Token> NoiseHandshake::tokensOf( int message_index ) const
{
  if( m_pattern == NoisePattern::IK )
  {
    if( message_index == 1 )
      return { Token::E, Token::ES, Token::S, Token::SS };
    return { Token::E, Token::EE, Token::SE };
  }
  if( message_index == 1 )
    return { Token::E };
  if( message_index == 2 )
    return { Token::E, Token::EE, Token::S, Token::ES };
  return { Token::S, Token::SE };
}

qsizetype NoiseHandshake::expectedSize( const QList<Token>& tokens, qsizetype payload_size ) const noexcept
{
  // Walks the tokens as the reader will: a key turns on at the first DH, and an s or the payload after it carries a tag.
  bool has_key = m_symmetric.hasKey();
  qsizetype size = 0;
  for( const Token token : tokens )
  {
    if( token == Token::E )
      size += c_keySize;
    else if( token == Token::S )
      size += c_keySize + ( has_key ? AesGcm::c_tagSize : 0 );
    else
      has_key = true;
  }
  return size + payload_size + ( has_key ? AesGcm::c_tagSize : 0 );
}

bool NoiseHandshake::mixDh( Token token )
{
  // Each token from the initiator's side: ee = DH( e, re ), es = DH( e_i, s_r ), se = DH( s_i, e_r ), ss = DH( s, rs ).
  QByteArray secret;
  bool ok = false;
  const bool local_ephemeral = token == Token::EE || ( token == Token::ES && m_isInitiator ) || ( token == Token::SE && !m_isInitiator );
  const bool remote_ephemeral = token == Token::EE || ( token == Token::ES && !m_isInitiator ) || ( token == Token::SE && m_isInitiator );
  const QByteArray& remote = remote_ephemeral ? m_remoteEphemeral : m_remoteStatic;
  if( remote.size() != c_keySize )
    return false;
  if( local_ephemeral )
    ok = X25519Utils::computeSharedSecret( m_ephemeralPrivate, remote, secret ); // OpenSSL refuses an all-zero output
  else
    ok = m_staticKey.computeRawSecret( remote, secret );
  if( ok )
    m_symmetric.mixKey( secret );
  SecretBytes::wipe( secret );
  return ok;
}

QByteArray NoiseHandshake::writeMessage( const QByteArray& payload )
{
  if( !isMyTurn() )
  {
    fail();
    return {};
  }
  const QList<Token> tokens = tokensOf( m_nextMessage );
  if( expectedSize( tokens, payload.size() ) > c_maxMessageSize )
  {
    fail();
    return {};
  }

  QByteArray message;
  for( const Token token : tokens )
  {
    bool ok = true;
    if( token == Token::E )
    {
      if( m_ephemeralPrivate.isEmpty() )
      {
        X25519Utils::Keypair keypair;
        ok = X25519Utils::generateKeypair( keypair );
        m_ephemeralPrivate = keypair.privateKey;
        m_ephemeralPublic = keypair.publicKey;
        SecretBytes::wipe( keypair.privateKey );
      }
      if( ok )
      {
        message.append( m_ephemeralPublic );
        m_symmetric.mixHash( m_ephemeralPublic );
      }
    }
    else if( token == Token::S )
    {
      message.append( m_symmetric.encryptAndHash( m_staticKey.publicKey(), &ok ) );
    }
    else
    {
      ok = mixDh( token );
    }
    if( !ok )
    {
      fail();
      return {};
    }
  }
  bool ok = false;
  message.append( m_symmetric.encryptAndHash( payload, &ok ) );
  if( !ok )
  {
    fail();
    return {};
  }
  ++m_nextMessage;
  if( isComplete() )
    wipeEphemeral();
  return message;
}

QByteArray NoiseHandshake::readMessage( const QByteArray& message, bool* ok )
{
  const auto refuse = [ this, ok ]()
  {
    fail();
    if( ok != nullptr )
      *ok = false;
    return QByteArray();
  };
  if( m_isFailed || m_nextMessage > messageCount() || initiatorWrites( m_nextMessage ) == m_isInitiator || message.size() > c_maxMessageSize )
    return refuse();
  const QList<Token> tokens = tokensOf( m_nextMessage );
  // Before any Diffie-Hellman: long enough for every token and the payload's tag.
  if( message.size() < expectedSize( tokens, 0 ) )
    return refuse();

  qsizetype offset = 0;
  for( const Token token : tokens )
  {
    bool step_ok = true;
    if( token == Token::E )
    {
      m_remoteEphemeral = message.mid( offset, c_keySize );
      offset += c_keySize;
      m_symmetric.mixHash( m_remoteEphemeral );
    }
    else if( token == Token::S )
    {
      const qsizetype size = c_keySize + ( m_symmetric.hasKey() ? AesGcm::c_tagSize : 0 );
      m_remoteStatic = m_symmetric.decryptAndHash( message.mid( offset, size ), &step_ok );
      offset += size;
    }
    else
    {
      step_ok = mixDh( token );
    }
    if( !step_ok )
      return refuse();
  }
  bool opened = false;
  QByteArray payload = m_symmetric.decryptAndHash( message.mid( offset ), &opened );
  if( !opened )
    return refuse();
  ++m_nextMessage;
  if( isComplete() )
    wipeEphemeral();
  if( ok != nullptr )
    *ok = true;
  return payload;
}

void NoiseHandshake::mixHash( const QByteArray& data )
{
  if( !m_isFailed && !m_isSplit )
    m_symmetric.mixHash( data );
}

bool NoiseHandshake::split( QByteArray& initiator_to_responder, QByteArray& responder_to_initiator )
{
  if( !isComplete() || m_isSplit )
    return false;
  m_finalHash = m_symmetric.handshakeHash();
  m_symmetric.split( initiator_to_responder, responder_to_initiator );
  m_isSplit = true;
  return true;
}

bool NoiseHandshake::isWiped() const noexcept
{
  return m_ephemeralPrivate.isEmpty() && m_symmetric.holdsNoSecret();
}

void NoiseHandshake::fail()
{
  m_isFailed = true;
  wipeEphemeral();
  m_symmetric.clear();
}

void NoiseHandshake::wipeEphemeral() noexcept
{
  SecretBytes::wipe( m_ephemeralPrivate );
  m_ephemeralPrivate.clear();
}
