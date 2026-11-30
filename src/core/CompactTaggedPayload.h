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


#ifndef MM_COMPACTTAGGEDPAYLOAD_H
#define MM_COMPACTTAGGEDPAYLOAD_H

#include <QByteArray>
#include <QList>

class CompactPairKeys;

/**
 * @class CompactTaggedPayload
 * @brief A clear content recognisable by chosen recipients only: CompactEnvelopeKind::Tagged, a truncated MAC each.
 *
 *     version 1 | kind 1 | slot count 1 | slots 8 x n | content kind 1 | content
 *
 * 3 bytes and 8 a slot around the content: 131 with c_slotCount slots, a
 * presence 161 in all. A slot is HMAC-SHA256( K_tag, sender key ||
 * recipient key || every byte after the slots )[0..8]. A match proves the
 * sender to that one recipient, as a signature would, but **nobody else
 * holding the sender's public key can recognise them** -- a signature lets
 * anyone they ever met do that.
 *
 * **Deliberately always c_slotCount slots** (fillUnusedSlots()), the unused
 * ones random: the number of chosen contacts does not leak. **Deliberately
 * the real slots first, not shuffled**: an outsider cannot tell a MAC from
 * random bytes, so their place says nothing.
 */
class CompactTaggedPayload
{
public:
  /** @brief The slots a packet carries, real and random. */
  static constexpr qsizetype c_slotCount = 16;

  /** @brief The size of one slot. */
  static constexpr qsizetype c_slotSize = 8;

  CompactTaggedPayload() = default;

  /** @brief Constructs a packet with no slot yet; content_kind is a CompactContentKind. */
  CompactTaggedPayload( quint8 content_kind, const QByteArray& content );

  [[nodiscard]] inline quint8 contentKind() const noexcept;
  [[nodiscard]] inline const QByteArray& content() const noexcept;
  [[nodiscard]] inline qsizetype slotCount() const noexcept;

  /** @brief Adds the slot of keys' peer, sent from the local side; false when keys are invalid or the slots are full. */
  [[nodiscard]] bool addRecipient( const CompactPairKeys& keys );

  /** @brief Fills the slots left, up to c_slotCount, with random bytes. */
  void fillUnusedSlots();

  /** @brief As fillUnusedSlots(), from filler (8 bytes a slot left): only for a fixed byte vector. False when its size is not that. */
  [[nodiscard]] bool fillUnusedSlotsWith( const QByteArray& filler );

  /** @brief True when one slot is the one keys' peer would compute sending to the local side: the sender proved to this recipient. */
  [[nodiscard]] bool isFromPeer( const CompactPairKeys& keys ) const;

  /** @brief The packet; empty for a content kind 0 or more slots than the count byte says. */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Decodes a packet built by toByteArray(), by this or a newer build.
   * @param bytes The packet (untrusted).
   * @param ok Set to false for a truncated stream, a kind byte other than Tagged, or a content kind 0.
   * @return The payload; default-constructed on failure.
   */
  [[nodiscard]] static CompactTaggedPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  quint8 m_contentKind{ 0 };
  QByteArray m_content;
  QByteArray m_afterSlots; // what every slot covers: content kind and content, as received
  QList<QByteArray> m_slots;
};

// Inline Functions
inline quint8 CompactTaggedPayload::contentKind() const noexcept { return m_contentKind; }
inline const QByteArray& CompactTaggedPayload::content() const noexcept { return m_content; }
inline qsizetype CompactTaggedPayload::slotCount() const noexcept { return m_slots.size(); }

#endif // MM_COMPACTTAGGEDPAYLOAD_H
