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

#ifndef MM_USERIDENTITYPAYLOAD_H
#define MM_USERIDENTITYPAYLOAD_H

#include "UserProfile.h"

#include <QByteArray>
#include <QDateTime>
#include <QMetaType>
#include <QString>

/**
 * @class UserIdentityPayload
 * @brief Network payload carried by a Message::Type::UserIdentity message, sent only in answer to a UserIdentityRequest.
 *
 * The "identity essentials", split out of UserProfile: displayName()
 * and color() only, plus the same lastModified() timestamp UserProfile
 * itself carries (both fields are stamped together by UserProfile's own
 * single "when did this change" clock -- see
 * UserProfile::lastModified()'s own doc comment -- so no separate
 * "identity-only" timestamp needed). Deliberately does not reuse
 * UserProfilePayload for this narrower purpose: sending the full struct
 * just to read two fields back out of it would defeat the entire reason
 * this split exists -- to keep the automatic, connect-time, ungated
 * path lean and free of the sensitive fields (email, phone, location,
 * ...) that now travel separately, on demand, gated by authorization.
 *
 * **e2ePublicKey**: this installation's raw X25519 end-to-end public
 * key (E2EIdentityKeyExchange::publicKey()), sent alongside
 * displayName/color for the same reason those are ungated and
 * automatic -- a public key is, definitionally, not secret, and every
 * peer needs it to ever encrypt anything TO this installation. May be
 * empty (this build predates E2E identity, or its generation failed) --
 * callers must treat an empty key as "nothing to pin," never as a
 * zero-filled key.
 *
 * **signingPublicKey and bindingSignature**: the sender's
 * Ed25519 signing key and its signature binding it to the sender's uuid
 * and E2E key (IdentityBinding). **Both or neither**: a payload
 * carrying one without the other reads as carrying neither -- a shape
 * rule, not a verification; whether the binding verifies is Core's.
 */
class UserIdentityPayload
{
public:
  /** @brief Constructs an empty (all-default) network payload. */
  UserIdentityPayload() = default;

  /**
   * @brief Constructs a network payload from a display name, color, timestamp, and E2E public key.
   * @param display_name The local user's own UserProfile::displayName().
   * @param color_hex The local user's own UserProfile::color().
   * @param last_modified The local user's own UserProfile::lastModified() -- the same clock that governs the extended fields too.
   * @param e2e_public_key This installation's raw 32 byte X25519 E2E public key (E2EIdentityKeyExchange::publicKey()); empty if none available.
   */
  UserIdentityPayload( const QString& display_name, const QString& color_hex, const QDateTime& last_modified, const QByteArray& e2e_public_key = QByteArray() );

  /**
   * @brief Constructs the payload a profile announces to every peer -- what Core::localIdentityPayload() sends.
   *
   * **The one place that picks which profile fields everyone gets**: the
   * rest travel only in a UserProfilePayload, to the peers
   * Core::canShareProfileWith() allows. ProfileSharing reads the split from
   * here, so the profile screen's "only your contacts see this" marks follow
   * this constructor instead of a list kept beside it.
   * @param profile The local user's own profile.
   * @param e2e_public_key As in the other constructor.
   */
  explicit UserIdentityPayload( const UserProfile& profile, const QByteArray& e2e_public_key = QByteArray() );

  /**
   * @brief Attaches the sender's signing key and its binding; both or neither, see the class comment.
   * @param signing_public_key The sender's raw 32-byte Ed25519 public key (SigningIdentity::publicKey()).
   * @param binding_signature IdentityBinding::sign()'s 64-byte signature over the sender's uuid, E2E key and this signing key.
   */
  void setSigningKey( const QByteArray& signing_public_key, const QByteArray& binding_signature );

  /** @brief Returns the carried display name. */
  [[nodiscard]] inline const QString& displayName() const noexcept;

  /** @brief Returns the carried color (hex string, e.g. "#8000FF"). */
  [[nodiscard]] inline const QString& colorHex() const noexcept;

  /** @brief Returns the carried timestamp; null/invalid if the sender's own profile has never been modified. */
  [[nodiscard]] inline const QDateTime& lastModified() const noexcept;

  /** @brief The carried profile fields as a UserProfile, every field it does not carry left empty -- what a peer that is not allowed the full profile knows of the sender. */
  [[nodiscard]] UserProfile profile() const;

  /** @brief Returns the carried raw X25519 E2E public key; empty if the sender had none to offer. */
  [[nodiscard]] inline const QByteArray& e2ePublicKey() const noexcept;

  /** @brief Returns the carried raw Ed25519 signing public key; empty if the sender sent none (or sent it without its binding). */
  [[nodiscard]] inline const QByteArray& signingPublicKey() const noexcept;

  /** @brief Returns the binding signature of signingPublicKey(); empty exactly when signingPublicKey() is. */
  [[nodiscard]] inline const QByteArray& bindingSignature() const noexcept;

  /**
   * @brief The sender's own identity card, as IdentityCardPayload bytes; empty when it has none.
   *
   * Carried undecoded, like a group snapshot's cards: only its owner signs
   * a card, so the identity exchange is where every Contact met directly
   * hands over the card an admin's snapshots then carry.
   */
  [[nodiscard]] inline const QByteArray& identityCard() const noexcept;
  /** @brief Sets identityCard(). */
  inline void setIdentityCard( const QByteArray& card_bytes );

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is malformed or of an unsupported version.
   * @return Reconstructed UserIdentityPayload; default-constructed on failure.
   */
  [[nodiscard]] static UserIdentityPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QString m_displayName;
  QString m_colorHex;
  QDateTime m_lastModified;
  QByteArray m_e2ePublicKey;
  QByteArray m_signingPublicKey;
  QByteArray m_bindingSignature;
  QByteArray m_identityCard;
};

// Inline Functions
inline const QString& UserIdentityPayload::displayName() const noexcept { return m_displayName; }
inline const QString& UserIdentityPayload::colorHex() const noexcept { return m_colorHex; }
inline const QDateTime& UserIdentityPayload::lastModified() const noexcept { return m_lastModified; }
inline const QByteArray& UserIdentityPayload::e2ePublicKey() const noexcept { return m_e2ePublicKey; }
inline const QByteArray& UserIdentityPayload::signingPublicKey() const noexcept { return m_signingPublicKey; }
inline const QByteArray& UserIdentityPayload::bindingSignature() const noexcept { return m_bindingSignature; }
inline const QByteArray& UserIdentityPayload::identityCard() const noexcept { return m_identityCard; }
inline void UserIdentityPayload::setIdentityCard( const QByteArray& card_bytes ) { m_identityCard = card_bytes; }

Q_DECLARE_METATYPE( UserIdentityPayload )

#endif // MM_USERIDENTITYPAYLOAD_H
