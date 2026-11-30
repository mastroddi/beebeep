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

#ifndef MM_DIALREASON_H
#define MM_DIALREASON_H

#include <QMetaType>

/**
 * @enum DialReason
 * @brief Why an outbound native dial is wanted -- what kind of dial the caller has, never what to do with it.
 *
 * The priority order, highest first: a dial the user asked for, one
 * toward a peer with messages waiting, the answer to a discovery
 * announcement, a saved known address, and last the optional ones gossip
 * and a re-dial produce. The call sites state which of these they have;
 * what follows from it -- now, later, or not at all -- is SmartDialer's
 * to decide.
 *
 * **Its own header, not SmartDialer::Reason**: it crosses from Core to
 * the network thread inside a queued signal (Core::directConnectRequested()),
 * and neither Core nor ServiceHost has any business including the dialer.
 *
 * **Deliberately no explicit numeric values**: process-local, never
 * persisted, never sent. The declaration order *is* the priority order,
 * and `NumDialReasons` sizes the counters in NetworkStats.
 */
enum class DialReason : quint8 {
  Manual,         /**< The user asked: the "+" dialog, the console's `connect_to_address`. */
  QueuedMessages, /**< A peer with messages waiting for it. */
  Discovery,      /**< The answer to a broadcast/multicast/Bonjour announcement. */
  LanFromBluetooth, /**< An address a peer linked over Bluetooth sent, on a network of ours (SmartLanFromBluetooth). */
  KnownAddress,   /**< An address saved from an earlier session, dialed at startup. */
  Gossip,         /**< An address a peer-list gossip reported. */
  Redial,         /**< Every link of a peer stopped answering (Core::redialSilentPeer()): dialed even while that silent connection stands. */
  NumDialReasons  /**< Sentinel one past the last real reason; never itself a reason. */
};

/**
 * @brief The reason's own name, as network_stats and the logs spell it.
 * @param reason Any value; one outside [0, NumDialReasons) reads "Unknown".
 * @return A static string, never null.
 */
[[nodiscard]] const char* dialReasonName( DialReason reason ) noexcept;

Q_DECLARE_METATYPE( DialReason )

#endif // MM_DIALREASON_H
