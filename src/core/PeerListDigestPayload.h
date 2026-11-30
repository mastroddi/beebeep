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

#ifndef MM_PEERLISTDIGESTPAYLOAD_H
#define MM_PEERLISTDIGESTPAYLOAD_H

#include <QByteArray>
#include <QMetaType>
#include <QUuid>

/**
 * @class PeerListDigestPayload
 * @brief Network payload carried by a Message::Type::PeerListDigest message: how many peers a full GossipPayload from this node would name, and the XOR of their uuids.
 *
 * Pushing the whole list of directly reachable peers at connect time and
 * again every gossipDigestIntervalTicks would cost N^2 bytes per node,
 * most of an idle node's traffic in a large mesh. A node pushes these 21
 * bytes instead, and only a receiver whose own view disagrees with them
 * asks for the list (Message::Type::PeerListRequest).
 *
 * **Uuids only, never addresses**: one peer is legitimately known under
 * different addresses by different observers (cable from one, Wi-Fi from
 * another, several links to the same peer), which would make two honest
 * digests disagree for ever. An address change keeps travelling as a
 * single-entry GossipPayload event.
 *
 * **Order-free**: XOR is commutative, so two nodes holding the same set
 * agree whatever order they learned it in -- which is what lets the
 * comparison be a 20-byte equality instead of a sorted list.
 *
 * **Not a security mechanism**: two different sets can collide, and a
 * collision only delays an update until either set changes again. Nothing
 * is trusted on the strength of a digest matching; the authoritative
 * answer is always the list itself.
 *
 * **xorOfUuids() is not a uuid**, only 16 bytes carried in one: the variant
 * and version bits of an XOR mean nothing. QUuid is used for it because
 * QDataStream gives it a fixed 16 bytes with no length prefix and no
 * allocation, and because it compares and logs as one value.
 *
 * **entryCount() is not bounded by GossipPayload's own
 * c_maxGossipEntries** (4096, which bounds a *decoded list*): above N =
 * 4096 an answered list would not decode at all and the two nodes would
 * simply ask again every gossipMinMsecsBetweenRequests. Far outside the
 * range the node is sized for.
 */
class PeerListDigestPayload
{
public:
  /** @brief Constructs the digest of an empty peer list: no entries, a null XOR. */
  PeerListDigestPayload() = default;

  /** @brief Returns how many entries the full list this digest stands for would hold. */
  [[nodiscard]] inline quint32 entryCount() const noexcept;

  /** @brief Returns the XOR of those entries' 16 raw uuid bytes -- see this class's own comment on why it is not itself a uuid. */
  [[nodiscard]] inline const QUuid& xorOfUuids() const noexcept;

  /**
   * @brief Folds one more peer uuid into this digest.
   *
   * The caller guarantees the uuid is not already in the set the digest
   * stands for: XOR is not idempotent, so folding the same uuid twice
   * takes it back out again.
   * @param user_uuid The peer's own persistent uuid, exactly as a GossipEntry carries it.
   */
  void addUuid( const QUuid& user_uuid );

  /**
   * @brief Takes one peer uuid back out of this digest, the exact inverse of addUuid().
   * @param user_uuid A uuid previously folded in; removing one that was never added produces a digest matching nothing.
   */
  void removeUuid( const QUuid& user_uuid );

  /** @brief True when both digests name the same number of entries and the same XOR. */
  [[nodiscard]] bool operator==( const PeerListDigestPayload& other ) const noexcept;

  /** @brief True when either the count or the XOR differs. */
  [[nodiscard]] bool operator!=( const PeerListDigestPayload& other ) const noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, 21 bytes, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   *
   * **Trailing bytes are ignored, not rejected**: a later format may append
   * a field, and this build should keep reading the three it knows rather
   * than fall silent against a newer peer. A leading version byte it does
   * not know is still refused outright -- that one says the layout of what
   * follows changed.
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is malformed or of an unsupported version.
   * @return Reconstructed PeerListDigestPayload; default-constructed on failure.
   */
  [[nodiscard]] static PeerListDigestPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  quint32 m_entryCount = 0;
  QUuid m_xorOfUuids;
};

// Inline Functions
inline quint32 PeerListDigestPayload::entryCount() const noexcept { return m_entryCount; }
inline const QUuid& PeerListDigestPayload::xorOfUuids() const noexcept { return m_xorOfUuids; }

Q_DECLARE_METATYPE( PeerListDigestPayload )

#endif // MM_PEERLISTDIGESTPAYLOAD_H
