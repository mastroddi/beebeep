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


#ifndef MM_LINKBYEREASON_H
#define MM_LINKBYEREASON_H

#include <QByteArray>
#include <QMetaType>
#include <QString>

/**
 * @enum LinkByeReason
 * @brief Why one side closes a link with a Bye -- the code the Bye carries in place of any text.
 *
 * **A code first**: whoever receives a Bye says why in its own language,
 * and its code can decide what follows (an end out of sight is neither a
 * failure nor a reason to retry). A text written by the sender would be in
 * the sender's language and could only be shown -- so a Bye may carry one
 * beside the code (packLinkBye()), for the logs of whoever receives it,
 * this build or an older one, never in place of the code.
 *
 * **Explicit values, append-only**: it crosses the wire. A value this
 * build does not know reads as Unspecified (unpackLinkBye()), never
 * as an error -- the link is closing anyway.
 */
enum class LinkByeReason : quint8 {
  Unspecified = 0,                    /**< No code, or one this build does not know. */
  HelloMalformed = 1,                 /**< The Hello could not be parsed. */
  HandshakeExpected = 2,              /**< Something other than a Hello arrived before the handshake. */
  NetworkPasswordMismatch = 3,        /**< The Hello could not be opened: the two network passwords differ. Never travels readable: its Bye goes as random bytes (HelloSeal::decoy()). */
  NoIdentityKey = 4,                  /**< The Hello carries no identity key. */
  InvalidLinkId = 5,                  /**< The Hello names no link, or not the one this side sent. */
  EncryptionPolicyIncompatible = 6,   /**< One side requires encryption, the other forbids it. */
  CompressionPolicyIncompatible = 7,  /**< One side requires compression, the other forbids it. */
  KeyExchangeFailed = 8,              /**< The session key could not be derived. */
  AuthenticationFailed = 9,           /**< A message failed authentication on an encrypted link. */
  IdentityNotProven = 10,             /**< The identity the peer presented is not the key its handshake proved. */
  TooManyBeforeIdentity = 11,         /**< Too many messages arrived before the peer's identity was confirmed. */
  IdentityTimeout = 12,               /**< The peer's identity was not confirmed in time. */
  KeepaliveTimeout = 13,              /**< The peer answered no keepalive for too long. */
  DuplicateLink = 14,                 /**< The two are already linked on another link of the same kind. */
  LinkClosed = 15,                    /**< This side no longer needs the link (a Bluetooth link let go). */
  OutOfSight = 16,                    /**< The two share no circle: they do not exist for each other. */
  SightNotDeclared = 17,              /**< The peer's circles did not arrive in time to judge whether the two are in sight. */
  HelloSealNewer = 18,                /**< The Hello is sealed in a format above this build's: a newer BeeBEEP, or another password (the format byte is not authenticated). Travels as HelloSeal::versionNotice(), read back as this code. */
  ConnectionIdle = 19,                /**< This side lets the Message connection go and keeps the link for the mesh (a Bluetooth link carrying no traffic). */
  IdentityInUse = 20,                 /**< The peer presents this side's own identity under another key: another installation using it. */
  TooMuchBeforeIdentity = 21,         /**< More bytes arrived before the peer's identity was confirmed than this side holds for a peer it does not know yet. */
  NotAnswered = 22,                   /**< A Bluetooth handshake this side does not answer: an IK sealed to another key, or an XX while it does not search. **Deliberately one reason for both**: a prober learns nothing of why. */
  LinkLimitReached = 23,              /**< This side holds as many links as it takes: of other keys under the peer's uuid, or in all. An older reader reads it as Unspecified, a plain Bye. */
  NumLinkByeReasons                   /**< Sentinel one past the last real reason; never itself a reason. */
};

/**
 * @brief The reason's own name, as the logs spell it.
 * @param reason Any value; one outside [0, NumLinkByeReasons) reads "Unknown".
 * @return A static string, never null.
 */
[[nodiscard]] const char* linkByeReasonName( LinkByeReason reason ) noexcept;

/** @brief The most a Bye's text keeps, in visible characters, written or read. */
inline constexpr int c_maxLinkByeTextLength = 200;

/**
 * @brief A Bye's data(): the code, then a text.
 *
 * The form: the code as one byte, a quint16 big-endian length, that many
 * bytes of UTF-8 text (none today). **Fields only grow**: a later build
 * appends after the text, which a reader skips by its length.
 * **The text is there from the first build** so that, the day a build
 * says something more than its code, every build that reads it -- this
 * one included -- logs it.
 *
 * @param reason Why the link closes; any value, written as its code.
 * @param text Cleaned and cut to c_maxLinkByeTextLength before it is written.
 */
[[nodiscard]] QByteArray packLinkBye( LinkByeReason reason, const QString& text = QString() );

/**
 * @brief Reads a Bye's data().
 *
 * **Never fails**: the link is closing anyway. Empty data or a code this
 * build does not know read as Unspecified; a missing length, or a length
 * past the end of the data, leaves the text empty; whatever follows the
 * text is ignored.
 *
 * @param data A Bye's data(); untrusted, any length.
 * @param text Optional: set to the Bye's text, cleaned (TextRules::cleanSingleLine()) and cut to c_maxLinkByeTextLength -- it comes from the peer.
 * @return The code.
 */
[[nodiscard]] LinkByeReason unpackLinkBye( const QByteArray& data, QString* text = nullptr );

Q_DECLARE_METATYPE( LinkByeReason )

#endif // MM_LINKBYEREASON_H
