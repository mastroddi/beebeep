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

#include "DialEndClassification.h"

namespace
{

/**
 * @brief True for an error our own machine caused -- no file descriptor left, no permission, a local address in use.
 *
 * Such a dial says nothing about the address it was going to: an
 * outcome backs the address off, and a hub out of file descriptors must
 * not push three hundred healthy peers into backoff.
 */
bool isLocalError( QAbstractSocket::SocketError socket_error ) noexcept
{
  switch( socket_error )
  {
  case QAbstractSocket::SocketAccessError:
  case QAbstractSocket::SocketResourceError:
  case QAbstractSocket::AddressInUseError:
  case QAbstractSocket::SocketAddressNotAvailableError:
  case QAbstractSocket::UnsupportedSocketOperationError:
  case QAbstractSocket::UnfinishedSocketOperationError:
  case QAbstractSocket::OperationError:
  case QAbstractSocket::TemporaryError:
    return true;
  default:
    return false;
  }
}

} // anonymous namespace

std::optional<DialOutcome> classifyDialEnd( const DialEndFacts& facts ) noexcept
{
  if( facts.handshakeCompleted )
    return DialOutcome::Handshaked;

  if( !facts.reachedPeer )
  {
    if( facts.connectTimedOut )
      return DialOutcome::Timeout;
    if( !facts.socketError.has_value() || isLocalError( *facts.socketError ) )
      return std::nullopt;
    if( *facts.socketError == QAbstractSocket::ConnectionRefusedError )
      return DialOutcome::Refused;
    return DialOutcome::Unreachable;
  }

  if( facts.receivedBye )
    return DialOutcome::Refused;

  // RemoteHostClosedError in practice -- a reset and a plain close alike --
  // but any error of an established socket is the peer's side or its path.
  if( facts.handshakeTimedOut || facts.socketError.has_value() )
    return DialOutcome::ClosedBeforeHello;

  return std::nullopt;
}

bool connectionEndFindsNobody( const DialEndFacts& facts ) noexcept
{
  if( facts.handshakeCompleted )
    return !facts.receivedBye && ( facts.keepaliveGaveUp || ( facts.socketError.has_value() && !isLocalError( *facts.socketError ) ) );

  const std::optional<DialOutcome> outcome = classifyDialEnd( facts );
  if( !outcome.has_value() )
    return false;

  switch( *outcome )
  {
  case DialOutcome::Timeout:
  case DialOutcome::Unreachable:
    return true;
  case DialOutcome::Refused:
    return !facts.receivedBye; // a TCP reset: no process listens there
  case DialOutcome::Handshaked:
  case DialOutcome::ClosedBeforeHello:
  case DialOutcome::NumDialOutcomes:
    break;
  }
  return false;
}
