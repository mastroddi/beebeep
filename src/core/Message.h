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

#ifndef MM_MESSAGE_H
#define MM_MESSAGE_H

#include "CoreTypes.h"
#include <QByteArray>
#include <QDateTime>
#include <QMetaType>
#include <QString>

/**
 * @class Message
 * @brief Generic transport envelope for one frame exchanged with a peer.
 *
 * Message deliberately knows nothing about routing or identity: it carries
 * only a classification, an opaque binary payload, and -- for the few
 * types whose receiver reads it -- the time it was transmitted. A previous revision also carried a local-only
 * correlation id, dropped once nothing in the codebase -- not even
 * Message's own comparison operators -- turned out to actually read it.
 * Everything type-specific
 * (who a chat message is for, which message a receipt acknowledges, ...)
 * lives inside the payload, decoded according to type() -- see e.g.
 * ChatMessagePayload for Message::Type::ChatMessage.
 *
 * Sender identity is not part of Message on purpose: once a connection's
 * handshake has completed, every Message arriving on it is known to come
 * from that connection's peer, so identity is a property of the connection,
 * not a field duplicated -- and trivially spoofable -- inside every payload.
 */
class Message
{
public:
  /**
   * @enum Type
   * @brief High-level classification of the message payload.
   */
  enum class Type {
    Undefined = -1, /**< Sentinel for a default-constructed or failed-to-decode Message. */
    SelfTest = 0, /**< Never constructed by production code -- the semantically-neutral placeholder the test suite uses throughout wherever it needs "some Message, don't care what kind" without risking that type tying it to a real feature's own handling. If ever actually received over the wire, falls through Core::onMessageReceived()'s own default: branch like any other type below FirstParsedType; see that constant's own comment. */
    Hello = 1, /**< Connection handshake message (key exchange, encryption/compression policy, listen port, link id). */
    Bye = 2, /**< Graceful connection close notice, carrying its LinkByeReason code and an optional text as data() (packLinkBye()). */
    Ping = 3, /**< Keepalive probe sent after a period of inactivity; answered with Pong. */
    Pong = 4, /**< Reply to a Ping, proving the peer is still alive. */
    Identity = 5, /**< Announces the sender's persistent QUuid right after the handshake completes; see Connection. */
    FirstParsedType = 6, /**< Not a real type of its own -- an alias for UserPreferences (same explicit value), marking the boundary Core::onMessageReceived() actually dispatches on. Everything below this (SelfTest/Hello/Bye/Ping/Pong/Identity) is transport-level, handled below Core entirely -- if one of them is ever received as a genuine post-handshake application message, it is logged locally and silently ignored, never worth an automatic reply. Mirrors NumMessageTypes's own "boundary marker, not a real value" role at the other end of the range. **Renumbered once, before any release**: the never-used System/Broadcast/Media were removed and ChatMessageReceipt moved up next to ChatMessage (it was the one dispatched type sitting below this boundary); the frame version floor of 100 drops every frame written under the earlier numbering, so no build misreads a type. Append-only from here on, like every other wire enum. */
    UserPreferences = FirstParsedType, /**< Announces the sender's UserPreferences right after connecting; see UserPreferencesPayload and Core::onMessageReceived(). */
    UserProfileRequest = 7, /**< Asks the peer for its UserProfile if newer than a given timestamp; see UserProfileRequestPayload. */
    UserProfile = 8, /**< Carries a full UserProfile, sent only in answer to a UserProfileRequest that found it newer; see UserProfilePayload. */
    UserAvatarRequest = 9, /**< Asks the peer for its UserAvatar if newer than a given timestamp; see UserAvatarRequestPayload. */
    UserAvatar = 10, /**< Carries a UserAvatar, sent only in answer to a UserAvatarRequest that found it newer; see UserAvatarPayload. */
    Group = 11, /**< Carries a CustomGroup's current snapshot -- an unconditional gossip push, arbitrated on receipt by GroupManager::applyIncomingGroupUpdate()'s own per-field LWW comparison; see GroupPayload. */
    ChatMessage = 12, /**< Carries a chat message's text/uuid/target group; always enqueued via the outbox, never sent immediately; see ChatMessagePayload and Core::sendChatMessage(). */
    ChatMessageReceipt = 13, /**< Acknowledges a ChatMessage's own delivery/read status; see ChatMessageReceiptPayload. */
    ChatMessageRead = 14, /**< Batch "everything from you in this chat up to timestamp T is Read" acknowledgment -- sent spontaneously after Core::markChatRead(), or in answer to ChatMessageReadRequest; see ChatMessageReadPayload. */
    ChatMessageReadRequest = 15, /**< Asks the peer for its current read cursor in one chat, sent on reconnect only when this local user has something still unread by them; see ChatMessageReadRequestPayload and Core::onPeerConnected(). */
    UserIdentityRequest = 16, /**< Asks the peer for its displayName/color if newer than a given timestamp; see UserIdentityRequestPayload. Sent automatically on every connect -- unlike UserProfileRequest, this is the always-on, ungated identity essentials a contact list/message bubble needs to render at all. */
    UserIdentity = 17, /**< Carries only displayName/color, sent only in answer to a UserIdentityRequest that found it newer; see UserIdentityPayload. The extended UserProfile fields travel separately, on demand, gated by Core::canShareProfileWith(). */
    Relay = 18, /**< Wraps an already-serialized Message on its way through one relay hop between two peers with no direct connection; see RelayEnvelopePayload. */
    PeerListGossip = 19, /**< Reports every userId this node currently considers online, with its last-known NetworkAddress -- feeds relay next-hop discovery; see GossipPayload. */
    FileTransferRequest = 20, /**< Asks the peer to start (or resume, from a given byte offset) streaming a file already announced via a ChatMessage's attachment; see FileTransferRequestPayload. */
    FileChunk = 21, /**< One slice of a file's bytes, addressed by byte offset rather than chunk index so it stays self-describing even outside the in-order delivery a single TCP stream always gives it; see FileChunkPayload. */
    FileChunkAck = 22, /**< Cumulative "everything up to this byte offset is safely written" acknowledgment driving the sender's sliding window; see FileChunkAckPayload. */
    FileTransferControl = 23, /**< Out-of-band state change for an in-progress file transfer -- reject/pause/resume/cancel, one payload/four actions rather than four near-identical types; see FileTransferControlPayload. */
    TypingIndicator = 24, /**< Ephemeral "this user is now typing / recording a voice note / idle" notice for one chat -- never persisted, never delivery-tracked; see TypingIndicatorPayload and Core::sendTypingIndicator(). */
    RelayRefusal = 25, /**< Sent back to the previous hop by a relay that could not forward an envelope, naming it by envelopeId and saying why; see RelayRefusalPayload. */
    ChatMessageReaction = 26, /**< Sets or removes the sender's own emoji reaction on one ChatMessage, addressed to every participant of that message's chat; persisted with the message, sender-side pending recipients survive a restart; see ChatMessageReactionPayload and Core::sendChatMessageReaction(). */
    LinkRetire = 27, /**< Transport-level, TCP only: the side with the smaller private uuid proposes closing one redundant link to the same peer, naming it by link id and sent on that link; handled by NetworkManager, never reaches Core. See LinkRetireProtocol. */
    LinkRetireAck = 28, /**< Answer to LinkRetire on the same link once the receiver stopped choosing it: everything either side sent on it before has arrived, so the proposer may say Bye. See LinkRetireProtocol. */
    PeerListDigest = 29, /**< How many peers a full PeerListGossip from the sender would name, and the XOR of their uuids -- 21 bytes in place of the whole list, at connect time and on every periodic refresh; see PeerListDigestPayload. */
    PeerListRequest = 30, /**< "Your digest matches nothing I expect: send me the list." Carries no payload at all -- see Core::onPeerListRequestReceived(), answered with one authoritative PeerListGossip. */
    PeerCheck = 31, /**< "Please check X": a group's member that is sure a peer stopped answering it -- and sure its own side works -- tells the group's other members over the direct links that exist. A hint, never a state: the receiver only probes X itself. See PeerCheckProtocol and SmartPeerCheck. */
    UnknownTypeNotice = 32, /**< "I could not read type N, I am <appVersion>": sent once per (peer, type) per run by a receiver that met a Message::Type it does not know, so the sender stops sending it to that peer and learns its version. Never answered by another notice. See UnknownTypeNoticePayload. */
    PluginData = 33, /**< A plugin session's traffic, one type for every plugin: its data() is a PluginDataKind byte then a PluginSessionControlPayload (start, end, ack -- what BeeBEEP itself acts on) or a PluginDataPayload (the plugin's own opaque bytes, with session id, sequence and DeliveryClass). See PluginDataFraming.h. */
    LiveChannelFrame = 34, /**< A live session's sealed LiveChannel frame carried on the direct TCP link when UDP is not proven (the fallback): data() is the very datagram LiveChannelFrame::seal() made, never re-sealed; the SmartSendClass Media class. Sent only to a peer whose own key material arrived in the session's Start or Ack( 0 ), which proves it knows the type. See UdpLiveChannel. */
    ChatMessageEdit = 35, /**< The sender's new text for an own ChatMessage already delivered, addressed to the recipients that have it; acknowledged by ChatMessageChangeAck, owed until then (persisted, re-queued at start). See ChatMessageEditPayload and Core::editChatMessage(). */
    ChatMessageDelete = 36, /**< The sender deletes an own ChatMessage for everyone: each copy becomes the placeholder. Acknowledged and owed like an edit; beats any edit. See ChatMessageDeletePayload and Core::deleteChatMessageForEveryone(). */
    ChatMessageChangeAck = 37, /**< "Your edit, deletion, vote or poll closing of this message is applied here" -- what settles a ChatMessageEdit, ChatMessageDelete, ChatPollVote or ChatPollClose on its sender's side. See ChatMessageChangeAckPayload. */
    ConnectionTestRequest = 38, /**< A connection test's question to the BeeBEEP its dial reached: is the dialed address yours, how do you see me, can you reach me back? Answered with ConnectionTestReply; never queued for later, never relayed by the requester. See ConnectionTestRequestPayload and Core::startConnectionTest(). */
    ConnectionTestReply = 39, /**< The answer to a ConnectionTestRequest, the same test id: the dialed address and port judged, the requester as seen, the answerer's version, the way back tried. See ConnectionTestReplyPayload. */
    IdentityCardRequest = 40, /**< The uuids, named by the receiver's own peer-list gossip, whose identity cards the sender asks for: they are known here only as gossip made them. Answered with IdentityCards; a direct-link question, never relayed. See IdentityCardRequestPayload. */
    IdentityCards = 41, /**< The identity cards an IdentityCardRequest asked for, each as its owner signed it; a uuid with no card held is absent. See IdentityCardsPayload. */
    ChatPollVote = 42, /**< The sender's own vote on a poll (a ChatMessage carrying a ChatPoll), addressed to every other participant of its chat; acknowledged by ChatMessageChangeAck once the receiver holds the poll, owed until then (persisted, re-queued at start). See ChatPollVotePayload and Core::votePoll(). */
    ChatPollClose = 43, /**< The poll's author closes it with the final count, which every copy takes in place of its votes; owed and acknowledged like an edit. See ChatPollClosePayload and Core::closePoll(). */
    LanEndpoints = 44, /**< The addresses the sender listens on in its local networks, sent over a Bluetooth link to a peer the link proves and whose preferences say LinkCapability::LanEndpoints, so the two try each other on a Wi-Fi they share where the broadcast does not reach. Never relayed. See LanEndpointsPayload and SmartLanFromBluetooth. */
    GroupDigest = 45, /**< Each CustomGroup the sender shares with the receiver -- only those the receiver is a member of in the sender's view -- and its 16-byte GroupDigest, posted once at connect in place of one Group snapshot per group. The receiver asks with GroupRequest for what differs. See GroupDigestPayload and Core::onGroupDigestReceived(). */
    GroupRequest = 46, /**< The groups whose digest differed, or that the asker does not hold: each answered with a Group snapshot, only to a member and at most once a minute per group. See GroupRequestPayload and Core::onGroupRequestReceived(). */
    PreferencesExchange = 47, /**< Sent the moment a link comes up, in place of the whole UserPreferences: the sender's own preferences' digest and the one it holds of the receiver's; each side sends its whole UserPreferences only when the other's held digest is not its current one. See PreferencesExchange and Core::onPreferencesExchangeReceived(). */
    GroupNotMember = 48, /**< An admin telling a peer it is no longer a member of a group, in place of the members snapshot it used to get: the group, the removed peer, the members stamp and the admin's signature, nothing of the members. Taken only from an admin of the receiver's own copy whose key verifies it, newer than its own members. See GroupNotMemberPayload and Core::onGroupNotMemberReceived(). */
    PresenceStatus = 49, /**< The sender's presence (Available, Busy, In a call, Away), over its direct links after the handshake: at link-up when it is not Available, and at each change. Never relayed, never in the Announce; paced per peer. See PresenceStatusPayload and Core::onPresenceStatusReceived(). */
    AnnounceBinding = 50, /**< The sender's anonymous Announce ids and the next ones, with its profile and avatar stamps: whoever hears an id afterwards knows it is the sender's. Sent as a link comes up, at every change of its ids, and when a stamp changes; all of it to a person of the sender's circle, only the current id of the link's own network to anybody else. See AnnounceBindingPayload and Core::onAnnounceBindingReceived(). */
    SightDeclaration = 51, /**< The first message a link carries after the handshake, the only one before the receiver's verdict: the sender's node class and its circles as ten tokens bound to the two ends and their E2E keys, padded. Each side judges only whether it accepts the other; its UserPreferences follow only to a peer it accepts. Sent again on every link when the sender's circles change. See SightDeclarationPayload, CircleLinkToken and Core::onSightDeclarationReceived(). */
    NumMessageTypes /**< Sentinel one past the last real type; deliberately no explicit value so it always auto-tracks however many are listed above. Never itself a real message type -- used only to range-check a value decoded from the wire (see fromByteArray()). */
  };

  /**
   * @brief The one type value never assigned: the frame's type byte is 8 bits, and 255 is kept for the day they run short.
   *
   * A later build may give it the meaning "the type is a header field"; a
   * reader of today takes it as a type it does not know (TypeOutOfRange)
   * and answers with its notice, as for any other. **Deliberately not an
   * enumerator of Type**: it would have to be named in every switch over
   * the type, and would read as a kind of message one may send.
   */
  static constexpr quint8 c_reservedTypeValue = 255;


  /**
   * @brief Returns the leading format byte this build writes on every serialized Message.
   *
   * Shown by `--version` next to the release. A reader accepts any value
   * from 100 on (fields only grow): the number says which fields a frame
   * carries, not whether two builds can talk.
   */
  [[nodiscard]] static quint8 networkFormatVersion() noexcept;
  /** @brief The lowest frame version read (100): every frame version since, this build's and any later one's, is at least this. */
  [[nodiscard]] static quint8 oldestReadableVersion() noexcept;

  /**
   * @brief Default constructor creating an empty, invalid message instance.
   */
  Message() = default;

  /**
   * @brief Constructs a Message with a classification and payload.
   * @param type Classification of the payload.
   * @param data Raw binary or text payload.
   */
  explicit Message( Message::Type type, QByteArray data = QByteArray() );

  /**
   * @brief Virtual destructor to support safe polymorphic deletion in derived classes.
   */
  virtual ~Message() = default;

  // Identifiers

  /**
   * @brief Checks whether the message carries a recognized Type.
   * @return True if type() is not Type::Undefined.
   */
  [[nodiscard]] inline bool isValid() const noexcept;

  // Payload Accessors

  /**
   * @brief Returns raw binary payload data.
   * @return Const reference to QByteArray payload.
   */
  [[nodiscard]] inline const QByteArray& data() const noexcept;

  /**
   * @brief Sets raw binary payload data (lvalue reference copy).
   * @param data Byte array payload to copy.
   */
  inline void setData( const QByteArray& data );

  /**
   * @brief Sets raw binary payload data using move semantics.
   * @param data Byte array payload to move.
   */
  inline void setData( QByteArray&& data ) noexcept;

  /**
   * @brief Converts raw binary payload to UTF-8 decoded text string.
   * @return Decoded QString representation of the payload.
   */
  [[nodiscard]] inline QString text() const;

  /**
   * @brief Encodes UTF-8 text string into the raw binary payload array.
   * @param text Text string to encode into m_data.
   */
  inline void setText( const QString& text );

  /**
   * @brief Encodes raw data into Base64 format.
   * @return Base64 encoded QByteArray.
   */
  [[nodiscard]] inline QByteArray toBase64() const;

  // Properties & Lifecycle

  /**
   * @brief Returns high-level message classification type.
   * @return Message::Type enumeration value.
   */
  [[nodiscard]] inline Message::Type type() const noexcept;

  /**
   * @brief Sets message classification type.
   * @param type Classification type to assign.
   */
  inline void setType( Message::Type type ) noexcept;

  // Transmission time

  /**
   * @brief Returns the sender's clock (UTC) when this message was transmitted; invalid on a received frame that carries none.
   *
   * **Transmission, not creation**: set at construction, and set again by
   * Core's outbox drain each time the message actually leaves, so a
   * message that waited for an offline peer carries the time it left. Only
   * the types carriesTransmissionTime() names put it on the wire; a frame
   * of any other type, or one stamped 0, is read with an invalid time,
   * never "now". A receiver never reads it as an absolute date -- the
   * sender's clock may be wrong by years -- only against a payload
   * timestamp written by the same clock (SmartChatMessagePlacement).
   * **Deliberately not called timestamp()**: a ChatMessage has one, often
   * in a variable called message too, and the two must never be confused.
   * @return Const reference to the transmission time.
   */
  [[nodiscard]] inline const QDateTime& transmissionTime() const noexcept;

  /**
   * @brief Sets the transmission time -- see transmissionTime().
   * @param dt The sender's clock at transmission.
   */
  inline void setTransmissionTime( const QDateTime& dt );

  /**
   * @brief Whether a frame of this type carries its transmission time on the wire.
   *
   * **The sender's choice, by type**: ChatMessage, ChatMessageEdit and
   * ChatMessageDelete, the three whose receiver reads it.
   * A reader takes a stamp on any type that carries one, so a later build
   * may stamp another type with no format change.
   * @param message_type The type about to be written.
   * @return true when toByteArray() writes the transmission time.
   */
  [[nodiscard]] static bool carriesTransmissionTime( Message::Type message_type ) noexcept;

  // Network Serialization

  /**
   * @brief Serializes the type and payload into a binary network format.
   *
   * Version (100) | type (8 bits) | header size H | H bytes of header
   * fields | data to the end. The one header field today is the
   * transmission time (8 bytes, msecs since the epoch, 0 for none),
   * written only for a type carriesTransmissionTime() names. **The frame
   * grows in its header, never after its data**: there is no data size,
   * so whoever hands bytes to fromByteArray() hands exactly one frame.
   *
   * @return Versioned binary representation suitable for transmission over a socket.
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @enum DecodeError
   * @brief Why fromByteArray() failed, for a caller that needs to react differently depending on the reason -- see that method's own comment.
   */
  enum class DecodeError {
    None, /**< fromByteArray() succeeded; *ok was set to true. Never itself a reason for failure. */
    FormatError, /**< The frame itself is malformed -- shorter than its three fixed bytes, or a header size reaching past its end. Deliberately NOT fatal to the connection: BeeBEEP stays permissive about any one bad frame as long as the connection as a whole keeps working. Header bytes after the last field this build knows are never an error: a newer build appended them. */
    VersionBelowFloor, /**< The leading version byte is below c_oldestReadableVersion (100): a development frame from before the "fields only grow" rule, never released. Dropped and counted like any other bad frame, the connection stays open: no single byte of a frame may close a connection. A version above this build's own is never an error. */
    TypeOutOfRange /**< The frame is otherwise well-formed -- version byte readable, its header within the frame -- but the type value itself falls outside [0, NumMessageTypes) for this build, c_reservedTypeValue included. Like FormatError, not fatal: this is exactly the shape a genuinely newer peer's message (a Message::Type this build has simply never heard of yet) would take. */
  };

  /**
   * @brief Deserializes a Message previously produced by toByteArray().
   * @param bytes Exactly one frame, as its transport bounded it: the data runs to its end.
   * @param ok Optional output flag set to false if the buffer is malformed or its version is below the oldest readable one.
   * @param out_error Optional; filled with why decoding failed (DecodeError::None on success) -- lets a caller (see ConnectionSocket::onReadyRead()) log and drop one bad frame and keep the connection open, whichever the reason; see DecodeError's own comment.
   * @param out_raw_type_value Optional; filled with the raw, out-of-range type value actually read from the wire when out_error is TypeOutOfRange -- the returned Message's own type() is always just Undefined on failure, so this is the only way to recover what the peer actually sent (e.g. to report it back in an automatic "type %1 not supported" reply). Left untouched for every other outcome.
   * @return Reconstructed Message; default-constructed (invalid) on failure.
   */
  [[nodiscard]] static Message fromByteArray( const QByteArray& bytes, bool* ok = nullptr,
                                               DecodeError* out_error = nullptr, qint32* out_raw_type_value = nullptr );

  /**
   * @brief Reads only the type out of a buffer produced by toByteArray(), without decoding anything else.
   *
   * **For counting, never for dispatching**: it skips every check
   * fromByteArray() makes past the version byte, so it says what a buffer
   * claims to be, not that the buffer is sound. NetworkStats uses it on
   * this side's own freshly-serialized bytes -- where soundness is not in
   * question and a second full decode of every outgoing message, purely to
   * label a counter, would be a real cost on the send path. Anything
   * arriving from a peer goes through fromByteArray() as before.
   *
   * @param bytes Buffer to peek at; typically the output of toByteArray().
   * @return The type read, or Type::Undefined if bytes is too short or its version is below the oldest readable one.
   */
  [[nodiscard]] static Message::Type peekType( const QByteArray& bytes ) noexcept;

  /**
   * @brief The enumerator's own name, for a log line, a JSON key or a counter table.
   *
   * **Hand-written on purpose**: Message is not a QObject and Message::Type
   * carries no Q_ENUM, so there is no QMetaEnum to ask; a switch with no
   * default makes the compiler point here the day a type is appended,
   * which a lookup table indexed by value would not.
   *
   * @param message_type The type to name.
   * @return Its C++ enumerator name, or "Unknown" for a value outside the enum.
   */
  [[nodiscard]] static QString typeName( Message::Type message_type );

  /**
   * @brief Whether a message of this type is one the peer is expected to answer, which is what arms the probe on send.
   *
   * **The list is deliberately short**: a ChatMessage and a
   * FileTransferRequest, the two things a user is actually waiting on.
   * Everything else is either unanswered by design (announcements,
   * receipts, typing indicators, gossip) or answered through the
   * peer's own tick-driven outbox -- the connect-time
   * identity/profile/avatar requests are the ones that matter here: in
   * a large mesh an answer to those can take seconds during a join, so
   * arming on them would report half the LAN as not responding every
   * time somebody arrives.
   *
   * A Ping is **not** in the list: it is not a message that arms a probe,
   * it is the probe (see KeepaliveClock::ProbeState).
   *
   * @param message_type The type about to be written.
   * @return true when an answer is expected soon enough to measure.
   */
  [[nodiscard]] static bool expectsAnAnswer( Message::Type message_type ) noexcept;

private:
  QByteArray m_data;                     /**< Raw binary or text payload. */

  Message::Type m_type{ Message::Type::Undefined }; /**< Classification type. */

  QDateTime m_transmissionTime;          /**< The sender's clock at transmission (UTC); invalid when a received frame carried none. */
};

static_assert( static_cast<int>( Message::Type::NumMessageTypes ) <= Message::c_reservedTypeValue,
               "the type is one byte on the wire and 255 is reserved: a type past 254 needs the header field c_reservedTypeValue names" );

// Inline Functions


inline bool Message::isValid() const noexcept { return m_type != Message::Type::Undefined; }

inline const QByteArray& Message::data() const noexcept { return m_data; }
inline void Message::setData( const QByteArray& data ) { m_data = data; }
inline void Message::setData( QByteArray&& data ) noexcept { m_data = std::move( data ); }

inline QString Message::text() const { return QString::fromUtf8( m_data ); }
inline void Message::setText( const QString& text ) { m_data = text.toUtf8(); }

inline QByteArray Message::toBase64() const { return m_data.toBase64(); }

inline Message::Type Message::type() const noexcept { return m_type; }
inline void Message::setType( Message::Type type ) noexcept { m_type = type; }


inline const QDateTime& Message::transmissionTime() const noexcept { return m_transmissionTime; }
inline void Message::setTransmissionTime( const QDateTime& dt ) { m_transmissionTime = dt; }


Q_DECLARE_METATYPE( Message )

#endif // MM_MESSAGE_H
