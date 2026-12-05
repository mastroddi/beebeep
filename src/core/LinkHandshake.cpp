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

#include "LinkHandshake.h"
#include "HandshakeFrame.h"
#include "LinkConfirmationKey.h"
#include "Message.h"
#include "SecretBytes.h"

namespace
{

/** The Message frame's header of a Hello: everything before its data, which the handshake hash binds. */
QByteArray helloHeader()
{
  return Message( Message::Type::Hello, QByteArray() ).toByteArray();
}

} // anonymous namespace

LinkHandshake::LinkHandshake( bool is_dialer, const LinkStaticKeyInterface& static_key )
  : m_noise( NoisePattern::XX, is_dialer, prologue(), static_key )
{
}

LinkHandshake::~LinkHandshake() = default;

QByteArray LinkHandshake::prologue()
{
  QByteArray bytes( c_prologueLabel, static_cast<qsizetype>( sizeof( c_prologueLabel ) ) );
  bytes.append( static_cast<char>( NoisePattern::XX ) );
  return bytes;
}

bool LinkHandshake::setEphemeralForTesting( const QByteArray& private_key, const QByteArray& public_key )
{
  return m_noise.setEphemeralForTesting( private_key, public_key );
}

QByteArray LinkHandshake::writeMessage( const LinkHelloPayload& payload )
{
  if( !m_noise.isMyTurn() || m_noise.isFailed() )
    return {};
  HandshakeFrame frame;
  frame.pattern = NoisePattern::XX;
  frame.messageIndex = m_noise.nextMessageIndex();
  const QByteArray header = helloHeader();
  m_noise.mixHash( header );
  frame.noiseMessage = m_noise.writeMessage( payload.toByteArray() );
  if( frame.noiseMessage.isEmpty() )
    return {};
  const QByteArray hello_frame = Message( Message::Type::Hello, frame.toByteArray() ).toByteArray();
  // The header hashed must be the one written: checked, never assumed.
  return hello_frame.startsWith( header ) ? hello_frame : QByteArray();
}

LinkHelloPayload LinkHandshake::readMessage( const QByteArray& hello_frame, Refusal* refusal )
{
  const auto refuse = [ refusal ]( Refusal why )
  {
    if( refusal != nullptr )
      *refusal = why;
    return LinkHelloPayload();
  };

  bool ok = false;
  const Message hello = Message::fromByteArray( hello_frame, &ok );
  if( !ok || hello.type() != Message::Type::Hello )
    return refuse( Refusal::Malformed );
  const HandshakeFrame frame = HandshakeFrame::fromByteArray( hello.data(), &ok );
  if( !ok )
    return refuse( Refusal::Malformed );
  if( frame.pattern != NoisePattern::XX || frame.messageIndex != m_noise.nextMessageIndex() || m_noise.isMyTurn() || m_noise.isFailed() )
    return refuse( Refusal::OutOfTurn );

  m_noise.mixHash( hello_frame.left( hello_frame.size() - hello.data().size() ) );
  const QByteArray payload_bytes = m_noise.readMessage( frame.noiseMessage, &ok );
  if( !ok )
    return refuse( Refusal::DoesNotOpen );
  const LinkHelloPayload payload = LinkHelloPayload::fromByteArray( payload_bytes, &ok );
  if( !ok )
    return refuse( Refusal::Malformed );
  if( refusal != nullptr )
    *refusal = Refusal::None;
  return payload;
}

bool LinkHandshake::finish( QByteArray& dialer_to_acceptor, QByteArray& acceptor_to_dialer, QByteArray& confirmation_key )
{
  dialer_to_acceptor.clear();
  acceptor_to_dialer.clear();
  confirmation_key.clear();
  // The dialer is Noise's initiator: Split()'s first key is its sending one.
  if( !m_noise.split( dialer_to_acceptor, acceptor_to_dialer ) )
    return false;
  if( !LinkConfirmationKey::derive( c_confirmationLabel, dialer_to_acceptor, acceptor_to_dialer, m_noise.handshakeHash(), confirmation_key ) )
  {
    SecretBytes::wipe( dialer_to_acceptor );
    SecretBytes::wipe( acceptor_to_dialer );
    dialer_to_acceptor.clear();
    acceptor_to_dialer.clear();
    return false;
  }
  return true;
}
