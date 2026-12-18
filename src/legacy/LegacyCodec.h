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

#ifndef MM_LEGACYCODEC_H
#define MM_LEGACYCODEC_H

#include "CircleList.h"
#include "LegacyFileInfo.h"
#include "LegacyHello.h"
#include "LegacyMessage.h"

#include <QByteArray>
#include <QChar>
#include <QString>
#include <QStringList>
#include <QUuid>

/**
 * @namespace LegacyCodec
 * @brief The old BeeBEEP 5.x text message format: LegacyMessage to and from its padded UTF-8 bytes, sub-field join/split, the HELLO layout and the network password hash.
 *
 * Pure functions, no I/O and no state. Encryption and framing are
 * deliberately not here (LegacyCipher, and the legacy socket): these bytes
 * are what the old `Protocol::fromMessage()` produces *before* either. Ported
 * from the old `Protocol` (`fromMessage`, `toMessage`, `helloMessage`,
 * `createUser`) and `Settings::hash()`, keeping their structure so a
 * side-by-side read against the old source stays easy.
 *
 * **Only old protocol >= 90 is spoken**: the old code's branches for
 * local-time (pre-68) timestamps are not ported, every timestamp is UTC.
 */
namespace LegacyCodec
{

/** Separates the 7 top-level fields of a message (U+2029). */
inline constexpr QChar c_fieldSeparator = QChar::ParagraphSeparator;

/** Separates the sub-fields inside `data` or `text` (U+2028). */
inline constexpr QChar c_subFieldSeparator = QChar::LineSeparator;

/** The old generation's encryption block size, which every encoded message is space-padded to a multiple of. */
inline constexpr int c_blockSize = 16;

/** The protocol version the bridge announces in its HELLO. */
inline constexpr quint64 c_bridgeProtocolVersion = 100;

/** The lowest old protocol version the bridge accepts: 5.8.4, the first with ECDH. */
inline constexpr quint64 c_minimumProtocolVersion = 90;

/**
 * The first old protocol with the delivery receipt, BEE-RECV (5.8.6): a peer
 * below it never acknowledges a message, and never knows the receipt.
 */
inline constexpr quint64 c_receivedProtocolVersion = 93;

/** The first old protocol known to have BEE-HELP: 5.8.6's (none of 5.8.4 has it). */
inline constexpr quint64 c_helpProtocolVersion = 95;

/**
 * The protocol version the bridge answers a pre-native BeeBEEP 6 with (see
 * isPreNativeNewGeneration()): below c_bridgeProtocolVersion, so that peer's
 * own bridge, which refuses a HELLO at c_bridgeProtocolVersion or above,
 * takes us for a 5.x.
 */
inline constexpr quint64 c_preNativeAnswerProtocolVersion = c_bridgeProtocolVersion - 1;

/**
 * The two values sub-field 15 of a Refused BEE-FILE can carry: the user
 * turned the file down, or local policy did it for them. A 5.8.6 peer sends
 * neither -- an absent reason means the user declined.
 */
inline constexpr QLatin1StringView c_refuseReasonUser( "user" );
inline constexpr QLatin1StringView c_refuseReasonPolicy( "policy" );

/** The datastream version the bridge announces in its HELLO; see LegacyKeyExchange::cipherKey() for what it selects. */
inline constexpr int c_bridgeDatastreamVersion = 18;

/**
 * @brief Returns the 8-char wire header of type, e.g. "BEE-CHAT".
 * @return An empty string for Undefined and NumTypes, which have no header.
 */
[[nodiscard]] QString headerForType( LegacyMessage::Type type );

/**
 * @brief True when an old peer speaking protocol_version knows type.
 *
 * **Deliberately one gate for every frame**: before 5.9.2 an old client closes its
 * connection on a message type it does not know, and the link comes back
 * only to be closed again at the next one. Everything the bridge writes
 * was known at c_minimumProtocolVersion but BEE-RECV and BEE-HELP.
 */
[[nodiscard]] bool isKnownToProtocol( LegacyMessage::Type type, quint64 protocol_version ) noexcept;

/** @brief Returns the type whose header is header, or Undefined for anything the old generation does not know either. */
[[nodiscard]] LegacyMessage::Type typeForHeader( const QString& header );

/**
 * @brief Encodes message as the old generation's UTF-8 text, space-padded to a multiple of c_blockSize.
 *
 * An invalid timestamp is sent as the current time: the old parser rejects
 * a message whose timestamp field is empty.
 * @return An empty array for a message of type Undefined.
 */
[[nodiscard]] QByteArray encode( const LegacyMessage& message );

/**
 * @brief Decodes bytes (already decrypted) produced by the old generation's encoder.
 *
 * Mirrors the old `Protocol::toMessage()`: at least 7 fields, a known
 * header, a non-zero id, numeric size and flags, an ISO timestamp; any
 * separator inside the trailing text is kept, and the text is trimmed to
 * the declared size to drop the padding.
 * @param bytes The text after decryption, padding included.
 * @param ok Set to false, and a default LegacyMessage returned, on any malformed field or unknown header.
 */
[[nodiscard]] LegacyMessage decode( const QByteArray& bytes, bool* ok = nullptr );

/** @brief Joins sub-fields with c_subFieldSeparator, as the old `data`/`text` layouts expect. */
[[nodiscard]] QString joinSubFields( const QStringList& sub_fields );

/** @brief Splits a `data`/`text` value on c_subFieldSeparator, keeping empty sub-fields (their position is their meaning). */
[[nodiscard]] QStringList splitSubFields( const QString& value );

/**
 * @brief Returns the old network password hash a HELLO carries in `data`: hex(SHA1(nickname + hex(SHA1(password)))).
 * @param nickname The nickname this HELLO announces, exactly as sent in the same HELLO: the hash covers it.
 * @param password The shared network password; empty (or the old default "*") means the old built-in "*6475*".
 *
 * **Old "signature" setting not supported**: nobody is known to use it, and a
 * peer that does refuses the bridge.
 */
[[nodiscard]] QString passwordHash( const QString& nickname, const QString& password );

/** @brief Builds the `BEE-CIAO` message carrying hello, all 15 sub-fields in the old order. */
[[nodiscard]] LegacyMessage helloMessage( const LegacyHello& hello );

/**
 * @brief Reads a `BEE-CIAO` message into a LegacyHello, as tolerantly as the old `Protocol::createUser()`.
 *
 * At least 4 sub-fields and a valid listener port are required; every
 * later sub-field may be missing. Status and datastream version fall back
 * to Online and 0 when not numeric.
 * @param message The `BEE-CIAO` message as decoded.
 * @param ok Set to false, and a default LegacyHello returned, if message is not a HELLO or those minimums are not met.
 */
[[nodiscard]] LegacyHello helloFromMessage( const LegacyMessage& message, bool* ok = nullptr );

/**
 * @brief Whether app_version, as a HELLO or a native profile carries it ("5.99.0-4669"), names a BeeBEEP 6 that cannot link natively with this one: below the first version that speaks today's native protocol (today the 5.99.0 and 5.99.1 betas).
 *
 * **Deliberately general**: a BeeBEEP 6 below that version meets this one
 * only through this bridge, as 5.x and 5.x, never through compatibility
 * code in the native protocol. Today they are the 5.99.0 beta, whose native
 * wire changed in place in 5.99.1, and the 5.99.1 beta, whose link declares
 * no circles (their use removed at 6.0.0); a native protocol
 * break after 6.0.0 raises the one constant, and the door stays.
 */
[[nodiscard]] bool isPreNativeVersion( const QString& app_version );

/**
 * @brief Whether hello comes from a pre-native BeeBEEP 6: a bridge HELLO (protocol c_bridgeProtocolVersion or above) whose appVersion isPreNativeVersion().
 *
 * Such a peer is admitted as a 5.x, never as the new generation it claims
 * to be: see asOldGenerationHello().
 */
[[nodiscard]] bool isPreNativeNewGeneration( const LegacyHello& hello );

/**
 * @brief hello with its user hash made an old generation's: a uuid-shaped hash becomes 64 hex digits of its own.
 *
 * **Deliberately never the uuid it names**: a 5.x HELLO proves no
 * identity, so a pre-native BeeBEEP 6 gets the uuid any 5.x gets -- from
 * the account it announces, else from this hash -- and never takes the
 * native identity its hash claims. The same hash every time for the same
 * peer, so its uuid stays the same across links.
 */
[[nodiscard]] LegacyHello asOldGenerationHello( const LegacyHello& hello );

/**
 * @brief Our circles as a HELLO's workgroups field: the names joined by `", "`, as the old client joins its list.
 *
 * **Safe both ways**: a circle holds no comma, so the old side splits it
 * back into exactly these names.
 */
[[nodiscard]] QString workgroupsFromCircles( const CircleList& circles );

/**
 * @brief An old peer's workgroups field as its circles: split at `", "`, as the old client splits it, each name through CircleName::fitted().
 *
 * Peer data, so never refused whole: a name the rules refuse otherwise (an
 * emoji), a repeat, or one past the list's room is skipped.
 */
[[nodiscard]] CircleList circlesFromWorkgroups( const QString& workgroups );

/**
 * @brief Builds the old discovery datagram: a plain (never encrypted) `BEE-BEEP` message announcing listener_port.
 * @param listener_port This host's TCP listener port, carried as the message text.
 * @param destination The address the datagram is sent to, carried as data: the old receiver only uses it to tidy its own list of addresses to probe, but logs a warning when it is missing.
 */
[[nodiscard]] QByteArray beepDatagram( quint16 listener_port, const QString& destination );

/**
 * @brief Reads the listener port out of an old discovery datagram.
 * @return False, leaving listener_port untouched, unless datagram decodes as a `BEE-BEEP` whose text is a port in 1-65535.
 */
[[nodiscard]] bool listenerPortFromBeepDatagram( const QByteArray& datagram, quint16& listener_port );

// File transfer

/** The old file transfer's chunk size: `FileTransferBufferSize`'s default, already a multiple of the cipher block. */
inline constexpr int c_fileTransferChunkSize = 65456;

/**
 * @brief Builds the `BEE-FILE` message carrying info: an offer on the chat connection, or the request and the header on the file port.
 *
 * The old `Protocol::fileInfoToMessage()` for protocol >= 86: the file name
 * as text, the 13 sub-fields as data, flag `Private`, plus `VoiceMessage` for
 * a voice note and `Refused` when refused is set (the old
 * `fileInfoRefusedToMessage()`). A non-empty `contentSha256` is appended as a
 * 14th sub-field, in hex -- only the bridge writes one (the old generation
 * never does), to any peer, since old parsers ignore trailing sub-fields.
 * @param info The file offered.
 * @param id The message id, minted by the caller as for any other outgoing message.
 * @param refused True to answer an offer with a refusal (flag `Refused`) instead of making one.
 */
[[nodiscard]] LegacyMessage fileMessage( const LegacyFileInfo& info, quint64 id, bool refused = false );

/**
 * @brief Reads a `BEE-FILE` message into a LegacyFileInfo, as tolerantly as the old `Protocol::fileInfoFromMessage()`.
 *
 * At least 4 sub-fields (port, size, id, password) are required; every
 * later one may be missing. A missing file hash falls back to the old
 * `fileInfoHashTmp()` of id, name and size; an out-of-range content type
 * is left at File; a starting position past the size is clamped to it; a
 * duration that is not a positive number becomes -1; a 14th sub-field
 * that is not 64 hex digits is ignored.
 * @param message The `BEE-FILE` message as decoded.
 * @param ok Set to false, and a default LegacyFileInfo returned, if message is not a `BEE-FILE`, has fewer than 4 sub-fields, or decodes to an invalid id or an empty name.
 */
[[nodiscard]] LegacyFileInfo fileInfoFromMessage( const LegacyMessage& message, bool* ok = nullptr );

/**
 * @brief Builds the receiver's confirmation frame for one chunk (the old `Protocol::fileTransferBytesArrivedConfirmation()`, protocol >= 82).
 *
 * `bytes U+2028 total U+2028 1|2 U+2028 ' '` as UTF-8, padded with '0' to a
 * multiple of c_blockSize; `2` tells the sender the receiver is pausing.
 * A raw frame, not a message: it goes through the cipher and the framing
 * but never through encode().
 * @param bytes_arrived The size of the chunk just received.
 * @param total_bytes_arrived The receiver's running total, the sender checks it against its own.
 * @param pausing True when the receiver is pausing the transfer: the sender stops after this chunk.
 */
[[nodiscard]] QByteArray bytesArrivedConfirmation( qint64 bytes_arrived, qint64 total_bytes_arrived, bool pausing );

/**
 * @brief Reads a confirmation frame (the old `Protocol::parseFileTransferBytesArrivedConfirmation()`).
 * @return False, leaving the out values untouched, unless the frame splits into at least 3 sub-fields whose first is a number; a non-numeric total reads as -1, a non-numeric command as "not pausing", exactly as the old parser does.
 */
[[nodiscard]] bool parseBytesArrivedConfirmation( const QByteArray& frame, qint64* bytes_arrived, qint64* total_bytes_arrived, bool* pausing );

/**
 * @brief The old `Protocol::fileInfoHash()`: hex SHA-256 of `name-size-dd.MM.yyyy-hh:mm:ss`.
 *
 * Not a content hash. The old side names its partial file with it and
 * resumes on it; the engine does the same and never trusts it for more.
 * @param file_name The name as offered, without its folder.
 * @param size The file's size in bytes.
 * @param last_modified Formatted as given: the old code formats the file's local modification time.
 */
[[nodiscard]] QString legacyFileHash( const QString& file_name, qint64 size, const QDateTime& last_modified );

/** @brief The old `Protocol::fileInfoHashTmp()`: hex SHA-256 of `id-name-size`, what a receiver uses when the offer carried no hash. */
[[nodiscard]] QString legacyFileHashTmp( quint64 id, const QString& file_name, qint64 size );

/**
 * @brief What names a file received from an old peer on this side: SHA-256 of the sender's uuid and the offer's file hash, 32 bytes.
 *
 * The attachment's `contentHash` Core keys its receive dedup, resume and
 * vault on, and the engine's partial file name (its hex).
 *
 * **Per sender, deliberately**: an old offer's file hash covers only name,
 * size and modification second (legacyFileHash()), so two old peers'
 * different files can share it. Keyed with the sender, only the same peer's
 * same offer collapses -- the one collision left is one peer offering two
 * different files alike in all three, which nothing on the wire tells apart.
 */
[[nodiscard]] QByteArray receivedFileIdentity( const QUuid& peer_uuid, const QString& file_hash );

/**
 * @brief The old all-users chat's private id: hex SHA1 of the old default chat name, the same on every 5.x installation.
 *
 * A `BEE-FILE` sent in the old "Chat with all users" carries it as chat
 * private id (old `Settings::defaultChatPrivateId()`); a chat message
 * there carries no group at all, so only file offers ever need it.
 */
[[nodiscard]] QString defaultChatPrivateId();

/**
 * @brief Mints a per-file password for an offer: 40 hex digits from the system random generator.
 *
 * The old side derives its own from a hash of random numbers, id, path
 * and size and only ever compares it verbatim, so any unguessable string
 * of the same shape does.
 */
[[nodiscard]] QByteArray newFilePassword();

} // namespace LegacyCodec

#endif // MM_LEGACYCODEC_H
