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

#ifndef MM_GOSSIPPAYLOAD_H
#define MM_GOSSIPPAYLOAD_H

#include "GossipEntry.h"

#include <QByteArray>
#include <QList>
#include <QMetaType>

/**
 * @class GossipPayload
 * @brief Network payload carried by a Message::Type::PeerListGossip message.
 *
 * Every peer (see GossipEntry's own comment on why it's a QUuid,
 * never a VNumber) this node currently considers online, together
 * with its last-known NetworkAddress -- sent whole to a peer that
 * asks for it (Message::Type::PeerListRequest) or when relaying is
 * turned on, and as a single-entry event when one peer joins,
 * changes or withdraws (mirrors old BeeBEEP's own "Hive"
 * mechanism). On receipt, a previously unknown peer triggers a
 * direct connection attempt to its reported NetworkAddress; either
 * way, the gossiping peer is registered as that peer's next hop in
 * RelayRoutingTable, keyed by the local VNumber
 * Core::onGossipMessageReceived() resolves/mints for it via
 * resolveOrMintUserId().
 *
 * Each GossipEntry may also carry a cached E2E public key -- see
 * GossipEntry's own comment.
 *
 * **The subjects' token lists ride after every entry** (version 2): one
 * list per entry written, in their order, in CircleSubjectToken's wire
 * form; a reader of version 1 stops at the entries and ignores the rest.
 * Past c_maxEntries the lists of the entries not kept are read and
 * dropped with them; a tail cut short is a truncated payload.
 */
class GossipPayload
{
public:
  /**
   * @brief Entries a sender never exceeds in one payload, and a reader keeps at most.
   *
   * **Read past, never refused**: a reader given more keeps the first of
   * them, reads the rest only to find what follows the list, and takes the
   * payload as not full whatever its flag says -- never authoritative on a
   * list it did not keep whole.
   */
  static constexpr qint32 c_maxEntries = 4096;

  /**
   * @brief The answer to a PeerListRequest: the whole list as a full one, or past c_maxEntries its first entries, not full.
   *
   * **The first by uuid, a stable order** (a set's own order moves with its
   * contents): two answers name mostly the same peers, so the asker's
   * picture does not churn; not full, so it only adds and never removes.
   */
  [[nodiscard]] static GossipPayload peerListAnswer( QList<GossipEntry> entries );

  /** @brief Constructs an empty (no entries) payload. */
  GossipPayload() = default;

  /** @brief Returns the reported peer list. */
  [[nodiscard]] inline const QList<GossipEntry>& entries() const noexcept;

  /** @brief Sets the reported peer list. */
  inline void setEntries( const QList<GossipEntry>& entries );

  /**
   * @brief True when this payload is the sender's whole list of directly reachable peers, not one or more single-entry events.
   *
   * **Only a full list may remove what it does not contain**: it is the
   * authoritative answer to a Message::Type::PeerListRequest, so a relay
   * candidate held through this sender and absent from it is gone --
   * which is what stops one lost withdrawal from making two nodes
   * disagree for ever. An event payload (an announcement, a withdrawal)
   * stays purely additive, as it always was, and a receiver that has not
   * asked for anything must never treat one as a complete picture. False
   * by default, so every sender has to say so on purpose.
   */
  [[nodiscard]] inline bool isFullList() const noexcept;

  /** @brief Marks this payload as the sender's whole peer list -- see isFullList(). */
  inline void setFullList( bool full_list ) noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is malformed or of an unsupported version.
   * @return Reconstructed GossipPayload; default-constructed on failure.
   */
  [[nodiscard]] static GossipPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QList<GossipEntry> m_entries;
  bool m_fullList = false;
};

// Inline Functions
inline const QList<GossipEntry>& GossipPayload::entries() const noexcept { return m_entries; }
inline void GossipPayload::setEntries( const QList<GossipEntry>& entries ) { m_entries = entries; }
inline bool GossipPayload::isFullList() const noexcept { return m_fullList; }
inline void GossipPayload::setFullList( bool full_list ) noexcept { m_fullList = full_list; }

Q_DECLARE_METATYPE( GossipPayload )

#endif // MM_GOSSIPPAYLOAD_H
