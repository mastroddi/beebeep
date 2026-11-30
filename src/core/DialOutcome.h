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

#ifndef MM_DIALOUTCOME_H
#define MM_DIALOUTCOME_H

#include <QtGlobal>

/**
 * @enum DialOutcome
 * @brief How an outbound native dial ended -- four ways to fail, not three.
 *
 * It tells "no answer" (a firewall) apart from "refused" (the host is
 * up, BeeBEEP is not), and from a fourth case: accepted, then closed
 * before any Hello -- the per-host cap of a busy peer. Which socket
 * facts map to which outcome is one function's decision, so a platform
 * that reports a failure differently is corrected in one place.
 *
 * **Deliberately no explicit numeric values**: process-local, only ever
 * counted; `NumDialOutcomes` sizes the counters in NetworkStats.
 */
enum class DialOutcome : quint8 {
  Handshaked,        /**< The dial reached a usable session key. */
  Refused,           /**< The host answered no: a TCP reset, or a peer that said Bye before any handshake. */
  Unreachable,       /**< The operating system gave up within its own time: no ARP answer, an ICMP unreachable, no route. Says nothing about the prefix. */
  Timeout,           /**< Silence until our own connect timeout: the signature of a firewall, the only outcome that counts against a prefix. */
  ClosedBeforeHello, /**< Accepted, then closed with no handshake and no Bye: a busy (or blocking) peer. */
  NumDialOutcomes    /**< Sentinel one past the last real outcome; never itself an outcome. */
};

/**
 * @brief The outcome's own name, as network_stats and the logs spell it.
 * @param outcome Any value; one outside [0, NumDialOutcomes) reads "Unknown".
 * @return A static string, never null.
 */
[[nodiscard]] const char* dialOutcomeName( DialOutcome outcome ) noexcept;

#endif // MM_DIALOUTCOME_H
