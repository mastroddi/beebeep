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


#ifndef MM_IDENTITYCARDPAYLOAD_H
#define MM_IDENTITYCARDPAYLOAD_H

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <QUuid>

class SigningIdentity;

/**
 * @class IdentityCardPayload
 * @brief A user's identity card, signed by its owner: uuid, name, color, both public keys and the profile version.
 *
 * The Announce's content without its network part, signed under
 * SigningLabels::c_identityCard and laid out as SignedPayloadLayout says
 * (format version, signature, fields). Self-authenticating whoever carries
 * it: a relay, another group member, Bluetooth.
 *
 * **What its signature proves is the Announce's**: whoever signed holds
 * that signing key and chose that uuid and E2E key -- anyone can make one
 * for a fresh uuid. What a card is worth comes from who hands it over: it
 * is applied only from a group snapshot signed by an admin whose signing
 * key is pinned, and pinned then as "introduced by" that admin
 * (Core::applyIdentityCard(), SmartIdentityJudge::judgeCard()).
 *
 * **The profile version and the color travel in it**: a member never met
 * may never be met, so the card is the only identity she has here; and
 * the snapshot's timestamps are the group's, which say nothing about
 * which of two cards of hers is newer. The version is her
 * UserProfile::lastModified(), which only grows (LastWriterStamp): no
 * timestamp of the card's own.
 */
class IdentityCardPayload
{
public:
  /** @brief Constructs an empty (all-default, unsigned) card. */
  IdentityCardPayload() = default;

  // Identity
  [[nodiscard]] inline const QUuid& uuid() const noexcept;
  inline void setUuid( const QUuid& uuid ) noexcept;
  [[nodiscard]] inline const QString& displayName() const noexcept;
  inline void setDisplayName( const QString& display_name );
  [[nodiscard]] inline const QString& colorHex() const noexcept;
  inline void setColorHex( const QString& color_hex );
  [[nodiscard]] inline const QByteArray& e2ePublicKey() const noexcept;
  inline void setE2EPublicKey( const QByteArray& e2e_public_key );
  /** @brief The owner's raw 32-byte Ed25519 key; set by sign() from the identity that signs. */
  [[nodiscard]] inline const QByteArray& signingPublicKey() const noexcept;
  /** @brief The owner's UserProfile::lastModified() when the card was made; invalid when it has none. */
  [[nodiscard]] inline const QDateTime& profileVersion() const noexcept;
  inline void setProfileVersion( const QDateTime& profile_version );

  // Signature
  /**
   * @brief Signs every field as they are now with signing_identity, and takes its public key as signingPublicKey().
   *
   * Call it last: every setter voids the signature.
   *
   * @return False for an invalid identity; the card is then left unsigned.
   */
  [[nodiscard]] bool sign( const SigningIdentity& signing_identity );

  /**
   * @brief True only when the signature is signing_public_key's, over the bytes as they arrived (or as sign() signed them).
   *
   * Silent on failure: peer data, counted by the receiver.
   */
  [[nodiscard]] bool verify( const QByteArray& signing_public_key ) const;

  /** @brief verify() with the carried signingPublicKey(): the card is its owner's own statement. */
  [[nodiscard]] inline bool verifySelf() const;

  [[nodiscard]] inline const QByteArray& signature() const noexcept;

  /** @brief True when the uuid, both keys and the signature are present and of their sizes -- the shape a receiver asks for before anything else. */
  [[nodiscard]] bool isWellFormed() const noexcept;

  // Wire
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Decodes a card built by toByteArray(), by this or a newer build.
   * @param bytes The card's bytes, as a peer sent them (untrusted).
   * @param ok Set to false only for a truncated or malformed stream; a newer format version is read, its extra fields ignored (and still covered by verify()).
   * @return The card, displayName() cleaned and cut as TextRules says; default-constructed on failure.
   */
  [[nodiscard]] static IdentityCardPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  [[nodiscard]] QByteArray fieldBytes() const;
  /** Any change to a field voids the signature: toByteArray() never sends a field its signature does not cover, and sign() comes last. */
  void invalidateSignature() noexcept;

  QUuid m_uuid;
  QString m_displayName;
  QByteArray m_e2ePublicKey;
  QByteArray m_signingPublicKey;
  QString m_colorHex;
  QDateTime m_profileVersion;
  QByteArray m_signature;
  QByteArray m_signedBytes; // what the signature covers: as received, or as sign() signed it
};


// Inline Functions
inline const QUuid& IdentityCardPayload::uuid() const noexcept { return m_uuid; }
inline void IdentityCardPayload::setUuid( const QUuid& uuid ) noexcept { invalidateSignature(); m_uuid = uuid; }
inline const QString& IdentityCardPayload::displayName() const noexcept { return m_displayName; }
inline void IdentityCardPayload::setDisplayName( const QString& display_name ) { invalidateSignature(); m_displayName = display_name; }
inline const QString& IdentityCardPayload::colorHex() const noexcept { return m_colorHex; }
inline void IdentityCardPayload::setColorHex( const QString& color_hex ) { invalidateSignature(); m_colorHex = color_hex; }
inline const QByteArray& IdentityCardPayload::e2ePublicKey() const noexcept { return m_e2ePublicKey; }
inline void IdentityCardPayload::setE2EPublicKey( const QByteArray& e2e_public_key ) { invalidateSignature(); m_e2ePublicKey = e2e_public_key; }
inline const QByteArray& IdentityCardPayload::signingPublicKey() const noexcept { return m_signingPublicKey; }
inline const QDateTime& IdentityCardPayload::profileVersion() const noexcept { return m_profileVersion; }
inline void IdentityCardPayload::setProfileVersion( const QDateTime& profile_version ) { invalidateSignature(); m_profileVersion = profile_version; }
inline bool IdentityCardPayload::verifySelf() const { return verify( m_signingPublicKey ); }
inline const QByteArray& IdentityCardPayload::signature() const noexcept { return m_signature; }

#endif // MM_IDENTITYCARDPAYLOAD_H
