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

#ifndef MM_LEGACYPROTOCOLTRANSLATOR_H
#define MM_LEGACYPROTOCOLTRANSLATOR_H

#include "GroupPayload.h"
#include "LegacyFileInfo.h"
#include "LegacyHello.h"
#include "LegacyMessage.h"
#include "Message.h"

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QList>
#include <QSet>
#include <QStringList>
#include <QUuid>

class LegacyDirectory;
class LegacyFileOfferLookup;
struct PluginMissedAttempt;

/**
 * @class LegacyProtocolTranslator
 * @brief Makes one old BeeBEEP 5.x peer look to Core like an ordinary native peer: LegacyMessage in, native Message out, and back.
 *
 * One instance per legacy connection, no I/O. Every call returns an Output:
 * native messages to hand to Core as if the peer had sent them, and legacy
 * messages to send to the peer.
 *
 * **An emulated native peer, not a Core that knows about legacy peers**: Core
 * keeps sending a legacy peer exactly what it sends everyone, and this class
 * answers on the peer's behalf. UserIdentityRequest and UserAvatarRequest get
 * a UserIdentity and a UserAvatar built from the peer's HELLO and VCard;
 * everything the old generation has no counterpart for (file transfer,
 * gossip, relay, read-cursor requests) is dropped. At handshake the
 * peer "announces" UserPreferences with relayMode Off and
 * participatesInDefaultChat on, so it joins BEEP, and "asks"
 * for our identity, profile and avatar the way a native peer does
 * (Core::onPeerConnected()), so Core answers with what it would send any peer
 * and the answers reach the old side as a VCard (below).
 *
 * **Our side reaches the old peer as one VCard, rebuilt on every change**:
 * the old VCard carries nickname, color, the profile fields and the photo
 * together, and a photo-less VCard clears the photo the old side has, so a
 * UserIdentity, a UserProfile and a UserAvatar from Core each update their
 * part of one local record, seeded from our own HELLO, and send the whole
 * record. Core gates UserProfile by contact status itself, so the old side
 * sees exactly the fields a native peer would. A VCard identical to the last
 * one sent (the HELLO's own nickname and color count as sent) is not
 * repeated.
 *
 * Chats map by the old flags: `Private` is the 1:1 chat (null group uuid), no
 * `Private` and no `GroupChat` is the old all-users chat, which is the native
 * BEEP (the default group uuid), and `GroupChat` is the
 * custom group its data names, through the shared LegacyDirectory. A group
 * message whose id cannot be mapped gets no delivery receipt, so the old side
 * honestly shows it undelivered.
 *
 * **Groups: old deltas in, native snapshots out, and back**: an old `BEE-GROU
 * Request` becomes a GroupPayload with every member as admin; an old
 * `Refused` ("I left") becomes the last snapshot of that group minus the
 * peer; an old `Delete` is dropped. A native Group snapshot becomes `Refused`
 * when the local user left, `Delete` when the peer is no longer a member, and
 * otherwise a `Request` -- unless a member cannot be described to the old
 * side, in which case nothing is sent.
 *
 * **Inbound message uuids are derived, not random**: a v5 uuid over the
 * peer's uuid, the old id, timestamp and text. The old id alone is only
 * unique within one old process run, but the old side resends a queued
 * message after a reconnect with the same id, timestamp and text, so the
 * derived uuid lets Core's own upsert drop the duplicate.
 *
 * **Receipts are correlated per connection**: the old ids of messages sent
 * to the peer (for its BEE-RECV) and of messages received from it (for
 * Core's DeliveryAck) are only remembered for this instance's lifetime, as
 * the old protocol itself only ever acknowledges on the live connection.
 *
 * **Read receipts are per chat**: the old BEE-READ means "I opened this
 * chat", so it becomes a ChatMessageRead naming no messages (all unread),
 * and a native ChatMessageRead, whichever messages it names, becomes one
 * BEE-READ for its chat.
 */
class LegacyProtocolTranslator
{
public:
  /** @brief What one translation step produced. */
  struct Output
  {
    /** @brief A file offer the peer made, to register with the engine under the uuid of the ChatMessage in toCore that announces it. */
    struct IncomingFileOffer
    {
      QUuid messageId;
      LegacyFileInfo info;
    };

    QList<Message> toCore;      ///< Native messages, as if sent by the peer.
    QList<LegacyMessage> toPeer; ///< Legacy messages to send to the peer.
    QList<IncomingFileOffer> incomingFileOffers; ///< Offers the peer made.
    QList<QUuid> refusedOutgoingOffers;         ///< Offers of ours the peer refused; their Reject is in toCore, the engine forgets them.
  };

  /**
   * @param peer_uuid The peer's QUuid; seeds the derived inbound message uuids.
   * @param local_uuid This installation's own uuid, to tell the local user apart in group member lists.
   * @param local_hello Our own HELLO as the peer received it: its nickname and color seed the VCard we send.
   * @param default_group_uuid BEEP's group privateUuid() (the native default chat).
   * @param directory The directory every legacy connection shares; must outlive this translator's calls.
   * @param file_offers The file offers made and received with this peer (the engine); null drops every attachment, as before the engine existed.
   */
  LegacyProtocolTranslator( const QUuid& peer_uuid, const QUuid& local_uuid, const LegacyHello& local_hello, const QUuid& default_group_uuid, LegacyDirectory& directory,
                            const LegacyFileOfferLookup* file_offers = nullptr );

  LegacyProtocolTranslator( const LegacyProtocolTranslator& ) = delete;
  LegacyProtocolTranslator& operator=( const LegacyProtocolTranslator& ) = delete;
  LegacyProtocolTranslator( LegacyProtocolTranslator&& ) = delete;
  LegacyProtocolTranslator& operator=( LegacyProtocolTranslator&& ) = delete;

  /**
   * @brief Records the peer's HELLO and announces the peer to Core: its UserPreferences, then its UserIdentity.
   * @param peer_hello The HELLO LegacyConnectionSocket accepted.
   */
  [[nodiscard]] Output onHandshakeCompleted( const LegacyHello& peer_hello );

  /** @brief Translates one message the peer sent. */
  [[nodiscard]] Output fromPeer( const LegacyMessage& message );

  /** @brief Translates one message Core sends to the peer, answering on the peer's behalf where the old generation has no counterpart. */
  [[nodiscard]] Output fromCore( const Message& message );

  /**
   * @brief The receipt a peer without BEE-RECV cannot send, for messages of ours it is proven to have read.
   *
   * Meant for a 5.x below LegacyCodec::c_receivedProtocolVersion, once a
   * PONG answered a PING written after them. An id we never gave, or one
   * already acknowledged, is skipped.
   * @param legacy_ids The old ids the messages went under.
   * @return The ChatMessageReceipts in toCore, none when no id was ours.
   */
  [[nodiscard]] Output deliveredWithoutReceipt( const QList<quint64>& legacy_ids );

  /** @return The display name Core was last told for the peer: the VCard nickname, else the HELLO nickname. */
  [[nodiscard]] inline const QString& peerDisplayName() const noexcept { return m_displayName; }

  /**
   * @brief Converts old chat text, rendered as HTML by the old client, to plain text.
   *
   * `<br>` becomes a newline, every other tag is removed, then `&lt;`,
   * `&gt;`, `&quot;`, `&nbsp;` and `&amp;` are unescaped, in that order
   * after the tags so an escaped `<` never turns into a tag.
   */
  [[nodiscard]] static QString plainTextFromLegacy( const QString& legacy_text );

  /**
   * @brief Converts plain text to what an old sender puts on the wire.
   *
   * **Only `<` and `>` are escaped**, exactly as the old
   * `Core::sendChatMessage()` does: the old receiver keeps `&` as is (its
   * link detection depends on it), so escaping it would show `&amp;` in
   * links. Newlines stay raw; the old receiver formats them itself.
   */
  [[nodiscard]] static QString legacyTextFromPlain( const QString& plain_text );

  /**
   * @brief Converts an old `SourceCode` message's text to a code message's: taken verbatim, its line endings LF, the newline the old dialog adds at its end removed.
   *
   * **No HTML is read in it**: the old sender skips its escaping for code,
   * and the old receiver escapes it itself to show it, so what arrives is
   * the code as typed -- a `<` in it is a `<`.
   */
  [[nodiscard]] static QString codeTextFromLegacy( const QString& legacy_text );

private:
  [[nodiscard]] Output chatFromPeer( const LegacyMessage& message );
  [[nodiscard]] Output receivedFromPeer( const LegacyMessage& message );
  [[nodiscard]] Output readFromPeer( const LegacyMessage& message );
  [[nodiscard]] Output userFromPeer( const LegacyMessage& message );
  [[nodiscard]] Output groupFromPeer( const LegacyMessage& message );
  [[nodiscard]] Output groupRequestFromPeer( const LegacyMessage& message, const QUuid& group_uuid, const QString& private_id, const QString& group_name, const QDateTime& last_modified );
  [[nodiscard]] Output groupRefusedFromPeer( const QUuid& group_uuid );
  [[nodiscard]] Output fileFromPeer( const LegacyMessage& message );

  [[nodiscard]] Output chatFromCore( const Message& message );
  /** @brief A missed attempt as the old side reads it: "<our name> tried to call you at <time>" (another day: the date too), in this side's language. */
  [[nodiscard]] QString missedAttemptLine( const PluginMissedAttempt& attempt ) const;
  [[nodiscard]] Output fileTransferControlFromCore( const Message& message );
  [[nodiscard]] Output receiptFromCore( const Message& message );
  [[nodiscard]] Output readFromCore( const Message& message );
  [[nodiscard]] Output typingFromCore( const Message& message );
  [[nodiscard]] Output identityRequestFromCore( const Message& message );
  [[nodiscard]] Output avatarRequestFromCore( const Message& message );
  [[nodiscard]] Output identityFromCore( const Message& message );
  [[nodiscard]] Output profileFromCore( const Message& message );
  [[nodiscard]] Output avatarFromCore( const Message& message );
  [[nodiscard]] Output groupFromCore( const Message& message );
  [[nodiscard]] Output presenceFromCore( const Message& message );

  [[nodiscard]] Message identityMessage() const;
  /**
   * @brief The 5.x status number as our PresenceStatus message for Core: 2 Busy, 3 Away, any other Available.
   *
   * **Deliberately no end and our clock**: a 5.x status lasts until the next
   * one or the link; each is stamped newer than the last, so the receiver,
   * which ignores an older status by the sender's clock, never drops one.
   */
  [[nodiscard]] Message presenceMessage( int legacy_status );
  [[nodiscard]] LegacyMessage localVCardMessage() const;
  [[nodiscard]] Output localVCardIfChanged();
  [[nodiscard]] LegacyMessage chatShapedMessage( LegacyMessage::Type type, const QUuid& group_uuid, bool* ok );
  [[nodiscard]] LegacyMessage groupMessage( LegacyMessage::Flag flag, const QString& private_id, const QString& group_name, const QDateTime& last_modified );
  [[nodiscard]] QUuid groupUuidOfChatShapedMessage( const LegacyMessage& message );
  [[nodiscard]] QUuid inboundMessageUuid( const LegacyMessage& message ) const;
  void logDroppedOnce( const QString& what );

  QUuid m_peerUuid;
  QUuid m_localUuid;
  QUuid m_defaultGroupUuid;
  LegacyDirectory& m_directory;
  const LegacyFileOfferLookup* mp_fileOffers;
  LegacyHello m_peerHello;

  QString m_displayName;
  QString m_color;
  QDateTime m_identityLastModified;
  QByteArray m_avatarPng;
  QDateTime m_avatarLastModified;
  qint64 m_lastPresenceSetAtMsecs = 0; ///< The stamp of the last 5.x status handed to Core: the next is newer.

  QStringList m_localVCardFields; ///< Our VCard's data sub-fields in old order, from our HELLO and what Core sent since.
  QByteArray m_localAvatarPng;    ///< Our avatar as Core last sent it; the VCard's photo.
  LegacyMessage m_lastVCardSent;  ///< The last VCard handed to the peer, so an identical one is not repeated.

  quint64 m_nextOutgoingId;
  QHash<quint64, QUuid> m_sentMessageUuids;     ///< Old id we gave a message sent to the peer -> its native uuid, for BEE-RECV.
  QHash<QUuid, quint64> m_receivedLegacyIds;    ///< Native uuid of a message from the peer -> its old id, for Core's DeliveryAck.
  QSet<QString> m_droppedKinds;
  QHash<QUuid, GroupPayload> m_groupSnapshotsFromCore; ///< The last snapshot of each group Core sent to this peer, for an old Refused.
  QHash<QUuid, GroupPayload> m_groupSnapshotsFromPeer; ///< The last snapshot built from the peer's own Request, used only while Core has sent none.
};

#endif // MM_LEGACYPROTOCOLTRANSLATOR_H
