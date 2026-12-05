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


#ifndef MM_ANNOUNCEPAYLOAD_H
#define MM_ANNOUNCEPAYLOAD_H

#include <QByteArray>
#include <QList>

class SigningIdentity;

/**
 * @class AnnouncePayload
 * @brief A node's signed reachability claim on the LAN, the Announce datagram: anonymous.
 *
 * "Some BeeBEEP is here: dial this port, and believe it for validitySecs()
 * seconds." It names nobody. Its id is the public half of a key made for
 * it alone (AnnounceId), and the Announce is signed by that key under
 * SigningLabels::c_announce, laid out as SignedPayloadLayout says: so it
 * verifies against its own id and nothing else, and nobody speaks under
 * an id whose key it does not hold. **Who is behind an id** is told only
 * inside a link (AnnounceBindingPayload), to a peer the link proved.
 *
 * **Circles as tokens** (CircleToken), only toward a network where they
 * count: a receiver learns which of its own circles the sender shares and
 * how many it has, never another circle's name.
 *
 * **Deliberately nothing that stays**: no uuid, name, long-term key,
 * profile stamp or start time; the counter is a sequence of this id, from 1.
 *
 * **The port at a fixed place**: counter, validity, flags, token count and
 * two reserved bytes come first, so the port sits at datagram offset 96 of
 * an Open Announce, where BeeBEEP 5.9.2 reads it to dial a new-generation
 * node; it reads nothing else of the Announce.
 */
class AnnouncePayload
{
public:
  /** @brief The bytes of an id. */
  static constexpr int c_idSize = 32;

  AnnouncePayload() = default;

  /** @brief The sender's id for this network: the 32-byte key it signs with; set by sign(). */
  [[nodiscard]] inline const QByteArray& id() const noexcept;
  [[nodiscard]] inline quint16 listenPort() const noexcept;
  inline void setListenPort( quint16 listen_port ) noexcept;

  /** @brief The validity T the sender declares, in seconds; the receiver clamps it to its own bounds. */
  [[nodiscard]] inline quint32 validitySecs() const noexcept;
  inline void setValiditySecs( quint32 validity_secs ) noexcept;
  /** @brief The "new here" flag of a starting node's first Announce: whoever hears it answers with its own, in unicast. */
  [[nodiscard]] bool isNewHere() const noexcept;
  void setNewHere( bool new_here ) noexcept;
  /** @brief Whether the sender is a relay (NodeClass::Relay): infrastructure, in everyone's sight. */
  [[nodiscard]] bool isRelay() const noexcept;
  void setRelay( bool relay ) noexcept;
  /** @brief The sequence of this id (AnnounceId::next()): a receiver ignores one not above the last it accepted under the id. */
  [[nodiscard]] inline quint64 counter() const noexcept;
  inline void setCounter( quint64 counter ) noexcept;

  /** @brief One CircleToken per circle the sender announces here; empty from a sender with none, or toward a network where circles do not count. */
  [[nodiscard]] inline const QList<QByteArray>& circleTokens() const noexcept;
  inline void setCircleTokens( const QList<QByteArray>& circle_tokens );

  /**
   * @brief Signs every field as they are now with the id's own key, which becomes id().
   *
   * Call it last: every setter voids the signature.
   * @return False for an invalid key; the payload is then left unsigned.
   */
  [[nodiscard]] bool sign( const SigningIdentity& id_key );

  /** @brief True only when the signature is id()'s, over the bytes as they arrived (or as sign() signed them). Silent on failure. */
  [[nodiscard]] bool verify() const;

  [[nodiscard]] inline const QByteArray& signature() const noexcept;

  /** @brief True when the id, the port and the signature are present and of their sizes -- the shape a receiver asks for before anything else. */
  [[nodiscard]] bool isWellFormed() const noexcept;

  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Decodes a payload built by toByteArray(), by this or a newer build.
   * @param bytes The payload's bytes, as the datagram carried them (untrusted).
   * @param ok Set to false only for a truncated or malformed stream; a newer format's extra fields are ignored (and still covered by verify()).
   * @return The payload; default-constructed on failure.
   */
  [[nodiscard]] static AnnouncePayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

  /**
   * @brief The most tokens this build writes: CircleToken::c_maxCount.
   *
   * **Deliberately not a bound on reading**: a later build may announce
   * more, and refusing its Announce would hide it. The count is one byte,
   * so a reader holds 255 tokens of eight bytes at most, all of them
   * judged: the one shared may be past the tenth.
   */
  static constexpr int c_maxCircleTokens = 10;

private:
  [[nodiscard]] QByteArray fieldBytes() const;

  /** Any change to a field voids the signature: toByteArray() never sends a field its signature does not cover, and sign() comes last. */
  void invalidateSignature() noexcept;

  QByteArray m_id;
  quint16 m_listenPort{ 0 };
  quint32 m_validitySecs{ 0 };
  quint8 m_flags{ 0 };
  quint64 m_counter{ 0 };
  QList<QByteArray> m_circleTokens;
  QByteArray m_signature;
  QByteArray m_signedBytes; // what the signature covers: as received, or as sign() signed it
};

// Inline Functions
inline const QByteArray& AnnouncePayload::id() const noexcept { return m_id; }
inline quint16 AnnouncePayload::listenPort() const noexcept { return m_listenPort; }
inline void AnnouncePayload::setListenPort( quint16 listen_port ) noexcept { invalidateSignature(); m_listenPort = listen_port; }
inline quint32 AnnouncePayload::validitySecs() const noexcept { return m_validitySecs; }
inline void AnnouncePayload::setValiditySecs( quint32 validity_secs ) noexcept { invalidateSignature(); m_validitySecs = validity_secs; }
inline quint64 AnnouncePayload::counter() const noexcept { return m_counter; }
inline void AnnouncePayload::setCounter( quint64 counter ) noexcept { invalidateSignature(); m_counter = counter; }
inline const QList<QByteArray>& AnnouncePayload::circleTokens() const noexcept { return m_circleTokens; }
inline void AnnouncePayload::setCircleTokens( const QList<QByteArray>& circle_tokens ) { invalidateSignature(); m_circleTokens = circle_tokens; }
inline const QByteArray& AnnouncePayload::signature() const noexcept { return m_signature; }

#endif // MM_ANNOUNCEPAYLOAD_H
