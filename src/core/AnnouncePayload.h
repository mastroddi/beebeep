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

#include "CircleList.h"
#include "NodeClass.h"

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <QUuid>

class SigningIdentity;

/**
 * @class AnnouncePayload
 * @brief A node's signed reachability claim on the LAN, the Announce datagram.
 *
 * "I am this uuid, under this name and these keys, dial me on this port,
 * and believe it for validitySecs() seconds." Signed by the sender's
 * SigningIdentity under SigningLabels::c_announce, laid out as
 * SignedPayloadLayout says (format version, signature, fields).
 *
 * **The signing public key travels in it**, and there is no separate
 * IdentityBinding signature: the Announce's own signature covers uuid,
 * E2E key and signing key together, which is what a binding proves.
 * What it does not prove -- and a binding outside a proven link would
 * not either -- is that the sender owns the E2E key: anyone can sign a
 * fresh uuid with a key of their own. So **the announced keys are
 * presented, never pinned**: verifySelf() is for a uuid we do not know
 * yet; a known uuid is verified with its pinned signing key, and an
 * Announce carrying an E2E or signing key other than the pinned one is
 * discarded (key continuity).
 *
 * **profileVersion and avatarVersion** are the sender's
 * UserProfile::lastModified() and UserAvatar::lastModified(): both only grow
 * (LastWriterStamp), and they are what the connect-time requests already
 * compare -- no second counter to persist.
 *
 * **circles**: the sender's CircleList, after the counter and
 * inside the signature, so that a receiver judges sight (CircleSight)
 * before any dial. Its wire form is bounded at CircleList::c_maxWireBytes,
 * which keeps the longest name and the fullest list within one datagram;
 * a longer list from another build is read and ignored, the sender then
 * read as having no circles.
 */
class AnnouncePayload
{
public:
  /** @brief Constructs an empty (all-default, unsigned) payload. */
  AnnouncePayload() = default;

  // Identity
  [[nodiscard]] inline const QUuid& uuid() const noexcept;
  inline void setUuid( const QUuid& uuid ) noexcept;
  [[nodiscard]] inline quint16 listenPort() const noexcept;
  inline void setListenPort( quint16 listen_port ) noexcept;
  [[nodiscard]] inline const QString& displayName() const noexcept;
  inline void setDisplayName( const QString& display_name );
  [[nodiscard]] inline const QByteArray& e2ePublicKey() const noexcept;
  inline void setE2EPublicKey( const QByteArray& e2e_public_key );
  /** @brief The sender's raw 32-byte Ed25519 key; set by sign() from the identity that signs. */
  [[nodiscard]] inline const QByteArray& signingPublicKey() const noexcept;
  [[nodiscard]] inline NodeClass nodeClass() const noexcept;
  inline void setNodeClass( NodeClass node_class ) noexcept;

  /** @brief The sender's circles; empty from a sender with none. */
  [[nodiscard]] inline const CircleList& circles() const noexcept;
  inline void setCircles( const CircleList& circles );

  // Versions of what a connection would fetch
  /** @brief The sender's UserProfile::lastModified(); invalid when it has none. */
  [[nodiscard]] inline const QDateTime& profileVersion() const noexcept;
  inline void setProfileVersion( const QDateTime& profile_version );
  /** @brief The sender's UserAvatar::lastModified(); invalid when it has no avatar. */
  [[nodiscard]] inline const QDateTime& avatarVersion() const noexcept;
  inline void setAvatarVersion( const QDateTime& avatar_version );

  // The claim
  /** @brief The validity T the sender declares, in seconds; the receiver clamps it to its own bounds. */
  [[nodiscard]] inline quint32 validitySecs() const noexcept;
  inline void setValiditySecs( quint32 validity_secs ) noexcept;
  /** @brief The "new here" flag of a starting node's first Announce: whoever hears it answers with its own, in unicast. */
  [[nodiscard]] bool isNewHere() const noexcept;
  void setNewHere( bool new_here ) noexcept;
  /** @brief The sender's 64-bit counter (AnnounceCounter): a receiver ignores one not above the last it accepted. */
  [[nodiscard]] inline quint64 counter() const noexcept;
  inline void setCounter( quint64 counter ) noexcept;

  // Signature
  /**
   * @brief Signs every field as they are now with signing_identity, and takes its public key as signingPublicKey().
   *
   * Call it last: every setter voids the signature.
   *
   * @return False for an invalid identity; the payload is then left unsigned.
   */
  [[nodiscard]] bool sign( const SigningIdentity& signing_identity );

  /**
   * @brief True only when the signature is signing_public_key's, over the bytes as they arrived (or as sign() signed them).
   *
   * Silent on failure: peer data, counted by the receiver, never logged above debug.
   */
  [[nodiscard]] bool verify( const QByteArray& signing_public_key ) const;

  /** @brief verify() with the carried signingPublicKey() -- for a uuid that has no pinned signing key yet, never for a known one. */
  [[nodiscard]] inline bool verifySelf() const;

  [[nodiscard]] inline const QByteArray& signature() const noexcept;

  /** @brief True when uuid, port and both keys are present and of their sizes -- the shape a receiver asks for before anything else. */
  [[nodiscard]] bool isWellFormed() const noexcept;

  // Wire
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Decodes a payload built by toByteArray(), by this or a newer build.
   * @param bytes The payload's bytes, as the datagram carried them (untrusted).
   * @param ok Set to false only for a truncated or malformed stream; a newer format version is read, its extra fields ignored (and still covered by verify()).
   * @return The payload, displayName() cleaned and cut as TextRules says; default-constructed on failure.
   */
  [[nodiscard]] static AnnouncePayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  [[nodiscard]] QByteArray fieldBytes() const;

  /** Any change to a field voids the signature: toByteArray() never sends a field its signature does not cover, and sign() comes last. */
  void invalidateSignature() noexcept;

  QUuid m_uuid;
  quint16 m_listenPort{ 0 };
  QString m_displayName;
  QByteArray m_e2ePublicKey;
  QByteArray m_signingPublicKey;
  NodeClass m_nodeClass{ NodeClass::Standard };
  QDateTime m_profileVersion;
  QDateTime m_avatarVersion;
  quint32 m_validitySecs{ 0 };
  quint8 m_flags{ 0 };
  quint64 m_counter{ 0 };
  CircleList m_circles;
  QByteArray m_signature;
  QByteArray m_signedBytes; // what the signature covers: as received, or as sign() signed it
};

// Inline Functions
inline const QUuid& AnnouncePayload::uuid() const noexcept { return m_uuid; }
inline void AnnouncePayload::setUuid( const QUuid& uuid ) noexcept { invalidateSignature(); m_uuid = uuid; }
inline quint16 AnnouncePayload::listenPort() const noexcept { return m_listenPort; }
inline void AnnouncePayload::setListenPort( quint16 listen_port ) noexcept { invalidateSignature(); m_listenPort = listen_port; }
inline const QString& AnnouncePayload::displayName() const noexcept { return m_displayName; }
inline void AnnouncePayload::setDisplayName( const QString& display_name ) { invalidateSignature(); m_displayName = display_name; }
inline const QByteArray& AnnouncePayload::e2ePublicKey() const noexcept { return m_e2ePublicKey; }
inline void AnnouncePayload::setE2EPublicKey( const QByteArray& e2e_public_key ) { invalidateSignature(); m_e2ePublicKey = e2e_public_key; }
inline const QByteArray& AnnouncePayload::signingPublicKey() const noexcept { return m_signingPublicKey; }
inline NodeClass AnnouncePayload::nodeClass() const noexcept { return m_nodeClass; }
inline void AnnouncePayload::setNodeClass( NodeClass node_class ) noexcept { invalidateSignature(); m_nodeClass = node_class; }
inline const CircleList& AnnouncePayload::circles() const noexcept { return m_circles; }
inline void AnnouncePayload::setCircles( const CircleList& circles ) { invalidateSignature(); m_circles = circles; }
inline const QDateTime& AnnouncePayload::profileVersion() const noexcept { return m_profileVersion; }
inline void AnnouncePayload::setProfileVersion( const QDateTime& profile_version ) { invalidateSignature(); m_profileVersion = profile_version; }
inline const QDateTime& AnnouncePayload::avatarVersion() const noexcept { return m_avatarVersion; }
inline void AnnouncePayload::setAvatarVersion( const QDateTime& avatar_version ) { invalidateSignature(); m_avatarVersion = avatar_version; }
inline quint32 AnnouncePayload::validitySecs() const noexcept { return m_validitySecs; }
inline void AnnouncePayload::setValiditySecs( quint32 validity_secs ) noexcept { invalidateSignature(); m_validitySecs = validity_secs; }
inline quint64 AnnouncePayload::counter() const noexcept { return m_counter; }
inline void AnnouncePayload::setCounter( quint64 counter ) noexcept { invalidateSignature(); m_counter = counter; }
inline bool AnnouncePayload::verifySelf() const { return verify( m_signingPublicKey ); }
inline const QByteArray& AnnouncePayload::signature() const noexcept { return m_signature; }

#endif // MM_ANNOUNCEPAYLOAD_H
