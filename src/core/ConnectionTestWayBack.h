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

#ifndef MM_CONNECTIONTESTWAYBACK_H
#define MM_CONNECTIONTESTWAYBACK_H

#include <QMetaType>
#include <QtGlobal>

/**
 * @enum ConnectionTestWayBack
 * @brief How the answerer of a connection test fared dialing the requester back -- the way back, carried in ConnectionTestReplyPayload.
 *
 * The answerer tries one plain TCP connection to the requester's host as
 * it sees it, on the listening port the requester's Hello declared, and
 * closes it as soon as it connects: what is tested is the path, not a
 * second link.
 *
 * **Explicit values, append-only**: it crosses the wire. A value this
 * build does not know is read as NotTried (ConnectionTestReplyPayload),
 * never as an error.
 */
enum class ConnectionTestWayBack : quint8 {
  NotTried = 0,    /**< Nothing was dialed: the answerer did not know where to (no link left to read the requester's address from). */
  Connected = 1,   /**< The TCP connection to the requester's listening port was established. */
  Refused = 2,     /**< The requester's host answered no: nothing listens there, or a firewall rejects. */
  NoAnswer = 3,    /**< Silence until the answerer's timeout: a firewall that drops, or a one-way network. */
  RateLimited = 4, /**< The answerer refused to dial back: this requester asked for too many tests too quickly. */
  Unreachable = 5, /**< The answerer's own system gave up at once: no route back to the requester. */
  NumConnectionTestWayBacks /**< Sentinel one past the last real value; never itself a value. */
};

/**
 * @brief The value's own name, as the logs and the console spell it.
 * @param way_back Any value; one outside [0, NumConnectionTestWayBacks) reads "Unknown".
 * @return A static string, never null.
 */
[[nodiscard]] const char* connectionTestWayBackName( ConnectionTestWayBack way_back ) noexcept;

Q_DECLARE_METATYPE( ConnectionTestWayBack )

#endif // MM_CONNECTIONTESTWAYBACK_H
