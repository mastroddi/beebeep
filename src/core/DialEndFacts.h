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

#ifndef MM_DIALENDFACTS_H
#define MM_DIALENDFACTS_H

#include "LinkByeReason.h"

#include <QAbstractSocket>
#include <QMetaType>

#include <optional>

/**
 * @struct DialEndFacts
 * @brief What an outbound dial's socket recorded by the time it ended -- the input to classifyDialEnd() and, for a dial or an established link, connectionEndFindsNobody().
 *
 * Facts only: nothing here is an interpretation. Which of them mean
 * "refused", "unreachable", "timeout" or "busy" is classifyDialEnd()'s
 * decision alone.
 *
 * **Deliberately bare camelCase fields**: a plain data holder, in the
 * style of ConnectionSocketConfig.
 */
struct DialEndFacts
{
  bool reachedPeer{ false };        /**< The TCP connection was established (QAbstractSocket::connected). */
  bool handshakeCompleted{ false }; /**< A usable session key was reached. */
  bool receivedBye{ false };        /**< The peer sent a Bye, before or after the handshake. */
  LinkByeReason byeReason{ LinkByeReason::Unspecified }; /**< The code that Bye carried. */
  std::optional<LinkByeReason> sentByeReason; /**< The code of the Bye this side sent, if it sent one: its own refusal of the peer (a Hello it could not open). */
  bool connectTimedOut{ false };    /**< Our own timer fired while the socket was still looking the host up or connecting. */
  bool handshakeTimedOut{ false };  /**< Our own timer fired after the TCP connect, with the handshake unfinished. */
  std::optional<QAbstractSocket::SocketError> socketError; /**< The first error the socket reported, if any. */
  bool keepaliveGaveUp{ false };    /**< Our keepalive declared an established link dead (a link's end, never a dial's). */
};

Q_DECLARE_METATYPE( DialEndFacts )

#endif // MM_DIALENDFACTS_H
