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

#ifndef MM_PEERCHECKPROTOCOL_H
#define MM_PEERCHECKPROTOCOL_H

#include <QByteArray>
#include <QString>
#include <QUuid>
#include <QtGlobal>

/**
 * @namespace PeerCheckProtocol
 * @brief Message::Type::PeerCheck, "please check X": the suspected peer and the group.
 *
 * **A free pack/unpack pair, not a Payload class**: a fixed-shape control
 * message of two fields, like LinkRetireProtocol's. Both ids are the
 * wire's QUuid -- the suspect's private uuid, the group's private uuid --
 * translated at the Core boundary, never a VNumber.
 *
 * **A hint, never a state**: nobody receiving it shows X as anything; it
 * only makes the receiver run its own probe of X (SmartPeerCheck). The
 * layout: suspect uuid (16), group uuid (16), big-endian, `Qt_6_0`;
 * trailing bytes are ignored, so a later build may append.
 *
 * Sent when a message X owes an answer to was written, X gave no byte
 * since -- a second Ping included -- and a read from another peer proved
 * the sender's side works.
 */
namespace PeerCheckProtocol
{

/**
 * @enum IgnoreReason
 * @brief Why a received PeerCheck led to no probe. Local only (counters, console), never on the wire.
 */
enum class IgnoreReason : quint8
{
  Undecodable = 0,  /**< The payload did not unpack. */
  UnknownPeer,      /**< X is nobody we know, or is us. */
  NotMember,        /**< The group is unknown, or the sender, X or we are not its members as we know them. */
  NotDirect,        /**< X is not Online over a native network link of ours: nothing of ours to probe. */
  AlreadyKnown,     /**< X is already not responding to us. */
  RateLimited,      /**< This sender already had a hint acted on within hintSenderIntervalMsecs. */
  PendingFull,      /**< hintMaxPending checks are already waiting. */
  Coalesced,        /**< A check of X is already waiting. */
  RecentRead,       /**< Something was read from X within hintRecentReadMsecs, when the check came due. */
  BusyOrMe,         /**< A link to X already had a question open, or its interface is in "connection problems". */
  NumIgnoreReasons  /**< Sentinel. */
};

/** @brief Packs one PeerCheck payload. */
[[nodiscard]] QByteArray pack( const QUuid& suspect_uuid, const QUuid& group_uuid );

/**
 * @brief Unpacks a PeerCheck payload.
 * @return True for two non-null uuids; the out-parameters are untouched otherwise.
 */
[[nodiscard]] bool unpack( const QByteArray& payload, QUuid& suspect_uuid, QUuid& group_uuid );

/** @brief The counter/console name of reason, e.g. "notMember". */
[[nodiscard]] QString ignoreReasonName( IgnoreReason reason );

} // namespace PeerCheckProtocol

#endif // MM_PEERCHECKPROTOCOL_H
