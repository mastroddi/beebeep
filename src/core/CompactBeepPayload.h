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


#ifndef MM_COMPACTBEEPPAYLOAD_H
#define MM_COMPACTBEEPPAYLOAD_H

#include <QByteArray>
#include <QList>
#include <QString>
#include <QUuid>

class CompactPairKeys;

/**
 * @class CompactBeepPayload
 * @brief A beep on a narrow link, to whoever hears it (the BEEP room): CompactContentKind::Beep, in a Signed envelope (amateur mode) or a Public one (a person's square).
 *
 *     version 1 | message uuid 16 | sender's time 4 | text length 2 | UTF-8
 *     version 2 | ... | name length 1 | name UTF-8 0-40 | slot count 1 | slots 8 x n
 *
 * 23 bytes and the text, then 2 and the name and the slots. The uuid is the
 * room message's own, random, as its copies over a Message link carry it,
 * so a copy by each way is one row; the time is epoch seconds to 2106, for
 * display only. Fixed-width integers big-endian, the uuid in RFC 4122
 * order, the text raw after its own 2-byte length -- never QDataStream's
 * QString (a 4-byte length and UTF-16).
 *
 * **The name** is the one the person chose to write under: in a Public
 * envelope, signed by a session key that names nobody, it is all a
 * listener sees. Empty in a Signed envelope, which has its callsign.
 *
 * **The slots** say who wrote it, to their contacts only: each is
 * HMAC-SHA256( the pair's K_tag, writer key || reader key || label ||
 * session key || uuid )[0..8] (CompactPairKeys::macFromLocal()), always
 * c_slotCount of them when there are any, the unused ones random -- as a
 * Tagged envelope's, so a listener cannot link them, and they change with
 * every beep. **Deliberately over the session key**: a contact's genuine
 * slots copied onto a beep signed by another key do not verify, so nobody
 * passes for a contact by replaying their slots. **Deliberately a label of
 * their own** in front: a MAC made for a Tagged envelope's bytes is never a
 * beep's slot.
 *
 * **Deliberately the uuid, not an id a public key would turn into one**: a
 * derivation from the sender's public signing key and a counter is
 * predictable, so anyone could send first under the next one and have the
 * sender's beep refused as a uuid already taken. The envelope's signature
 * covers the uuid with the rest.
 *
 * **Deliberately no text limit of its own beyond the length field**: the
 * room's bytes are the composer's limit, not the format's.
 */
class CompactBeepPayload
{
public:
  /** @brief The bytes the content adds before the text: version, uuid, time, length. */
  static constexpr qsizetype c_overhead = 23;

  /** @brief The bytes the content adds after the text, with no name and no slot: the two lengths. */
  static constexpr qsizetype c_trailerOverhead = 2;

  /** @brief The most UTF-8 bytes the length field can say. */
  static constexpr qsizetype c_maxTextBytes = 65535;

  /** @brief The most UTF-8 bytes of a name this build writes. */
  static constexpr qsizetype c_maxNameBytes = 40;

  /** @brief The slots a beep with slots carries, real and random. */
  static constexpr qsizetype c_slotCount = 16;

  /** @brief The size of one slot. */
  static constexpr qsizetype c_slotSize = 8;

  CompactBeepPayload() = default;
  CompactBeepPayload( const QUuid& message_uuid, quint32 sent_at_secs, const QString& text, const QString& name = QString() );

  [[nodiscard]] inline const QUuid& messageUuid() const noexcept;
  [[nodiscard]] inline quint32 sentAtSecs() const noexcept;
  [[nodiscard]] inline const QString& text() const noexcept;
  /** @brief The writer's name, as it arrived: the reader cleans it as any name. Empty from a first version. */
  [[nodiscard]] inline const QString& name() const noexcept;
  [[nodiscard]] inline qsizetype slotCount() const noexcept;

  /** @brief Adds the slot of keys' peer, for a beep signed by session_public_key; false when keys are invalid or the slots are full. */
  [[nodiscard]] bool addRecipient( const CompactPairKeys& keys, const QByteArray& session_public_key );

  /** @brief Fills the slots left, up to c_slotCount, with random bytes. */
  void fillUnusedSlots();

  /** @brief As fillUnusedSlots(), from filler (8 bytes a slot left): only for a fixed byte vector. False when its size is not that. */
  [[nodiscard]] bool fillUnusedSlotsWith( const QByteArray& filler );

  /** @brief Whether a slot is keys' peer's, for a beep signed by session_public_key: every slot compared, found or not. */
  [[nodiscard]] bool isFromPeer( const CompactPairKeys& keys, const QByteArray& session_public_key ) const;

  /** @brief The content's bytes; empty for a null uuid, a text over c_maxTextBytes or a name over c_maxNameBytes in UTF-8. */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Decodes a content built by toByteArray(), by this or a newer build.
   * @param bytes The content's bytes (untrusted); trailing bytes are a newer build's fields, ignored.
   * @param ok Set to false only for a truncated stream.
   * @return The content; default-constructed on failure. Its uuid may be null: the caller drops such a beep.
   */
  [[nodiscard]] static CompactBeepPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  [[nodiscard]] QByteArray slotData( const QByteArray& session_public_key ) const;

  QUuid m_messageUuid;
  quint32 m_sentAtSecs{ 0 };
  QString m_text;
  QString m_name;
  QList<QByteArray> m_slots;
};

// Inline Functions
inline const QUuid& CompactBeepPayload::messageUuid() const noexcept { return m_messageUuid; }
inline quint32 CompactBeepPayload::sentAtSecs() const noexcept { return m_sentAtSecs; }
inline const QString& CompactBeepPayload::text() const noexcept { return m_text; }
inline const QString& CompactBeepPayload::name() const noexcept { return m_name; }
inline qsizetype CompactBeepPayload::slotCount() const noexcept { return m_slots.size(); }

#endif // MM_COMPACTBEEPPAYLOAD_H
