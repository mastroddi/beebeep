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

#ifndef MM_CHATMESSAGEPUBLICSENDER_H
#define MM_CHATMESSAGEPUBLICSENDER_H

#include <QByteArray>
#include <QJsonObject>
#include <QMetaType>
#include <QString>

#include <optional>

/**
 * @struct ChatMessagePublicSender
 * @brief Who wrote a BEEP row that no user did: a stranger over Bluetooth under a session key, or a venue under its own.
 *
 * Plain data holder, **never on the LAN's wire**: what the Public envelope
 * said of its writer, kept in the row's JSON beside a ChatMessage whose
 * senderId() is ID_PUBLIC_SENDER. **Deliberately no User minted from the
 * air**: a session key rotates every quarter of an hour and would fill the
 * users with people nobody can find again; a row that came from a contact
 * or a LAN peer has a User, and its origin is read live from it.
 *
 * The name is the one the packet carried, cleaned as any name; the key is
 * whole (32 bytes), shown only as shortFingerprint().
 */
struct ChatMessagePublicSender
{
  /** @brief Who the key is. **Persisted** by name: explicit values, append-only. */
  enum class Kind : quint8
  {
    Person = 0, /**< A person's session key, rotated with their beacon id. */
    Venue = 1,  /**< A venue's stable key, authorised by BeeBEEP's announcer key. */
    NumKinds
  };

  /** @brief The size of the Ed25519 key a sender is known by. */
  static constexpr qsizetype c_keySize = 32;

  Kind kind{ Kind::Person };
  QString name;                        /**< As the packet carried it, cleaned as a name. */
  QByteArray key;                      /**< The Ed25519 key the envelope was signed with, whole. */
  quint32 authorisationSerial{ 0 };    /**< A venue's authorisation's serial; 0 for a person. */
  quint32 authorisationExpiryAtSecs{ 0 }; /**< When a venue's authorisation ends, epoch seconds; 0 for a person. */
  bool authorisationTimeUnchecked{ false }; /**< A venue's expiry not judged: the receiver's clock was not trusted when it came. */

  [[nodiscard]] bool isValid() const noexcept { return key.size() == c_keySize; }
  [[nodiscard]] bool operator==( const ChatMessagePublicSender& other ) const = default;

  /** @brief The first four bytes of SHA-256 of the key, "A1B2 C3D4": what tells two senders under one name apart. Empty when invalid. */
  [[nodiscard]] QString shortFingerprint() const;

  /** @brief A stable lower-case name for kind, for the JSON and the console ("person", "venue"). */
  [[nodiscard]] static QString kindName( Kind kind );
  /** @brief The kind kindName() names; nullopt for a name this build does not know. */
  [[nodiscard]] static std::optional<Kind> kindFromName( const QString& name );

  /** @brief The sender as a ChatMessage's JSON row and the console show it: the key in base64, a venue's authorisation only for a venue. */
  [[nodiscard]] QJsonObject toJsonObject() const;
  /** @brief A sender from toJsonObject()'s shape; a kind this build does not know reads as Person, a key not whole leaves it invalid. */
  [[nodiscard]] static ChatMessagePublicSender fromJsonObject( const QJsonObject& json );
};

Q_DECLARE_METATYPE( ChatMessagePublicSender )

#endif // MM_CHATMESSAGEPUBLICSENDER_H
