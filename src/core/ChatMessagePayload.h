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

#ifndef MM_CHATMESSAGEPAYLOAD_H
#define MM_CHATMESSAGEPAYLOAD_H

#include "ChatMention.h"
#include "ChatMessageAttachment.h"
#include "ChatPollBlock.h"
#include "ChatTextFormat.h"
#include "GroupInvitation.h"
#include "GroupInvitationAnswer.h"
#include "PluginInvitation.h"
#include "PluginInvitationAnswer.h"
#include "PluginMissedAttempt.h"

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QMap>
#include <QMetaType>
#include <QString>
#include <QUuid>

/**
 * @class ChatMessagePayload
 * @brief Network payload carried by a Message::Type::ChatMessage message.
 *
 * Distinct from ChatMessage, which is the DB-shaped domain entity (local
 * VNumber ids, per-recipient receipt tracking) -- none of which means
 * anything to the peer receiving the message. ChatMessagePayload carries
 * only what actually needs to cross the network: the message's global
 * identity, its text, and -- when the chat is a group chat -- the target
 * group's identity. groupUuid is left null for a private 1-to-1 chat
 * message; the sender itself is not part of this payload, since it is
 * established by the connection the message arrived on, not by the peer's
 * say-so.
 *
 * Serialized with QDataStream, not JSON: this travels inside
 * Message::data() on the same hot path as every other Message, so it uses
 * the same compact binary format rather than paying JSON's text-parsing and
 * per-field-name overhead (see Message::toByteArray()). ChatMessage's own
 * toJsonObject()/fromJsonObject() remain JSON, since those serve the DB
 * layer's different priorities (query flexibility, schema evolution).
 *
 * **An absent field costs nothing on the wire**: the head is the format
 * byte, a quint32 of WireFlag bits, the message uuid, the group uuid only
 * when its bit is set, the text and the send time; then one length-prefixed
 * block per set bit from WireFlag::Attachment up, in bit order, each led by
 * its own format byte. A 1:1 text is its words plus 33 bytes.
 *
 * **Fields only grow as bits**: a new field is a new bit, appended, with
 * or without a block; the format byte stays. A reader stops at the first
 * bit it does not know -- every later one is newer, and so is its block --
 * and a block grows inside, by its own format byte, like any payload.
 */
class ChatMessagePayload
{
public:
  /**
   * @brief What the payload's flag word says is there. **On the wire**: the bit numbers never change, a new one is appended before NumWireFlags.
   *
   * The first three are the head's (no block); from Attachment up each set
   * bit has one length-prefixed block, in this order.
   */
  enum class WireFlag : quint8
  {
    GroupUuid = 0,               /**< The group's uuid follows the message's: a group message. */
    TextUtf16 = 1,               /**< The text is UTF-16 big-endian; clear: UTF-8 (WireText). */
    AutoResponse = 2,            /**< Written by the sender's client, not typed. */
    Attachment = 3,              /**< The file the message announces. */
    Reply = 4,                   /**< The reply-to snapshot; its excerpt UTF-8 or UTF-16 by the block's own flag. */
    Forward = 5,                 /**< The forward-from snapshot. */
    Mentions = 6,                /**< Who the message calls with "@Name". */
    EditedAt = 7,                /**< When the sender last edited it. */
    DeletedAt = 8,               /**< When the sender deleted it for everyone. */
    GroupInvitation = 9,         /**< A group invitation. */
    GroupInvitationAnswer = 10,  /**< The answer to one. */
    PluginInvitation = 11,       /**< A plugin session invitation, its category inside. */
    PluginInvitationAnswer = 12, /**< The answer to one. */
    PluginMissedAttempt = 13,    /**< PluginMissedAttempt's own bytes. */
    Poll = 14,                   /**< ChatPollBlock's own bytes; the question is the text. */
    TextFormat = 15,             /**< ChatTextFormat's own bytes; absent for prose. */
    NumWireFlags                 /**< Sentinel. Bit 31 is kept for a second flag word, the day one is needed. */
  };

  /** @brief Constructs an empty network payload. */
  ChatMessagePayload() = default;

  /**
   * @brief Constructs a network payload for a chat message.
   * @param message_uuid Global unique identifier of the message.
   * @param text Chat text content.
   * @param group_uuid Target group's identity; null for a private 1-to-1 message.
   * @param timestamp When the sender sent this message; null if not set.
   * @param is_auto_response True if this message was generated automatically by the sender's own client, not typed by a human.
   * @param attachment The attachment data
   */
  explicit ChatMessagePayload( const QUuid& message_uuid,
                               const QString& text,
                               const QUuid& group_uuid = QUuid(),
                               const QDateTime& timestamp = QDateTime(),
                               bool is_auto_response = false,
                               const ChatMessageAttachment& attachment = ChatMessageAttachment() );

  /**
   * @brief Returns the message's globally unique identifier.
   * @return Const reference to the message QUuid.
   */
  [[nodiscard]] inline const QUuid& messageUuid() const noexcept;

  /**
   * @brief Sets the message's globally unique identifier.
   * @param uuid Message QUuid.
   */
  inline void setMessageUuid( const QUuid& uuid ) noexcept;

  /**
   * @brief Returns the target group's identity.
   * @return Const reference to the group QUuid; null for a private message.
   */
  [[nodiscard]] inline const QUuid& groupUuid() const noexcept;

  /**
   * @brief Sets the target group's identity.
   * @param uuid Group QUuid; pass a null QUuid for a private message.
   */
  inline void setGroupUuid( const QUuid& uuid ) noexcept;

  /**
   * @brief Checks whether this chat message targets a group rather than a private 1-to-1 chat.
   * @return True if groupUuid() is non-null.
   */
  [[nodiscard]] inline bool isGroupChat() const noexcept;

  /**
   * @brief Returns the chat text content.
   * @return Const reference to the text.
   */
  [[nodiscard]] inline const QString& text() const noexcept;

  /**
   * @brief Sets the chat text content.
   * @param text Chat text.
   */
  inline void setText( const QString& text );

  /**
   * @brief Returns when the sender sent this message.
   * @return Const reference to the timestamp; null if not set.
   */
  [[nodiscard]] inline const QDateTime& timestamp() const noexcept;

  /**
   * @brief Sets when the sender sent this message.
   * @param timestamp Send timestamp.
   */
  inline void setTimestamp( const QDateTime& timestamp ) noexcept;

  /**
   * @brief Checks whether this message was generated automatically by the sender's own client, not typed by a human.
   * @return True if this is an automatic reply.
   */
  [[nodiscard]] inline bool isAutoResponse() const noexcept;

  /**
   * @brief Sets whether this message was generated automatically by the sender's own client.
   * @param is_auto_response True if this is an automatic reply.
   */
  inline void setAutoResponse( bool is_auto_response ) noexcept;

  /**
   * @brief Returns the file, if any, announced by this chat message -- see ChatMessageAttachment's own doc comment.
   * @return Const reference to the attachment; an empty fileName means no attachment.
   */
  [[nodiscard]] inline const ChatMessageAttachment& attachment() const noexcept;

  /**
   * @brief Sets the file announced by this chat message.
   * @param attachment The attachment; pass a default-constructed one for none.
   */
  inline void setAttachment( const ChatMessageAttachment& attachment ) noexcept;

  /**
   * @brief Sets this payload's reply-to reference -- a denormalized snapshot, sent inside the same payload a reply is sent as.
   * @param reply_to_message_uuid The original message's own uuid.
   * @param reply_to_sender_uuid The original message's own sender, as *their* uuid -- never a local VNumber, which means nothing to the peer receiving this (see Core::resolveOrMintUserId()'s own boundary-translation role for every other cross-peer identity in this codebase).
   * @param reply_to_text_excerpt A short, client-truncated snapshot of the original message's own text.
   * @param reply_to_attachment The original message's own attachment snapshot -- fileName/isVoiceMessage/durationMs only, see ChatMessage::replyToAttachment().
   */
  inline void setReplyTo( const QUuid& reply_to_message_uuid, const QUuid& reply_to_sender_uuid, const QString& reply_to_text_excerpt,
                          const ChatMessageAttachment& reply_to_attachment = ChatMessageAttachment() );

  /** @brief Returns the original message's own uuid; null if this payload isn't a reply. */
  [[nodiscard]] inline const QUuid& replyToMessageUuid() const noexcept;

  /** @brief Returns the original message's own sender, as their uuid; null if this payload isn't a reply. */
  [[nodiscard]] inline const QUuid& replyToSenderUuid() const noexcept;

  /** @brief Returns the original message's own text excerpt; empty if this payload isn't a reply. */
  [[nodiscard]] inline const QString& replyToTextExcerpt() const noexcept;

  /** @brief Returns the original message's own attachment snapshot; an empty fileName if it had none or this payload isn't a reply. */
  [[nodiscard]] inline const ChatMessageAttachment& replyToAttachment() const noexcept;

  /** @brief Checks whether this payload carries a reply-to reference. @return True if replyToMessageUuid() is non-null. */
  [[nodiscard]] inline bool isReply() const noexcept;

  /**
   * @brief Sets this payload's forward-from reference -- its own denormalized snapshot.
   * @param forwarded_from_sender_uuid The original message's own sender, as *their* uuid -- never a local VNumber, same reasoning as setReplyTo()'s own reply_to_sender_uuid.
   * @param forwarded_from_sender_name The original sender's own display name at forward time.
   */
  inline void setForwardedFrom( const QUuid& forwarded_from_sender_uuid, const QString& forwarded_from_sender_name );

  /** @brief Returns the original message's own sender, as their uuid; null if this payload isn't forwarded. */
  [[nodiscard]] inline const QUuid& forwardedFromSenderUuid() const noexcept;

  /** @brief Returns the original sender's own display name snapshot; empty if this payload isn't forwarded. */
  [[nodiscard]] inline const QString& forwardedFromSenderName() const noexcept;

  /** @brief Checks whether this payload carries a forward-from reference. @return True if forwardedFromSenderUuid() is non-null. */
  [[nodiscard]] inline bool isForwarded() const noexcept;

  /** @brief The group invitation this message carries (WireFlag::GroupInvitation); invalid when it is not an invitation. */
  [[nodiscard]] inline const GroupInvitation& invitation() const noexcept;
  /** @brief Sets invitation(). */
  inline void setInvitation( const GroupInvitation& invitation );

  /** @brief The answer to a group invitation this message carries (WireFlag::GroupInvitationAnswer); invalid when it is not one. */
  [[nodiscard]] inline const GroupInvitationAnswer& invitationAnswer() const noexcept;
  /** @brief Sets invitationAnswer(). */
  inline void setInvitationAnswer( const GroupInvitationAnswer& answer );

  /**
   * @brief A newer sender's blocks this build does not know, kept as they came; empty when none came (almost always).
   *
   * **Kept, never interpreted, never re-sent under our name**: the flag word,
   * the first bit this build does not know, and every byte after its last
   * known block, so that a later BeeBEEP reads them back with
   * newerBlocks() -- a message stored before an upgrade keeps what its
   * sender wrote. The encoding: a format byte (1), that first unknown bit,
   * the quint32 flag word, then the raw bytes (QDataStream Qt_6_0,
   * BigEndian). At most c_maxNewerWireBytes; more is dropped with a
   * warning, the message kept.
   */
  [[nodiscard]] inline const QByteArray& newerWire() const noexcept;

  /**
   * @brief The blocks a newerWire() holds, by bit, read in bit order from its first unknown bit up.
   *
   * For a later build, which reads each with its own block readers. Bit 31,
   * kept for a second flag word, is never read as a block.
   * @param newer_wire A value newerWire() returned, as stored.
   * @param ok Set false for a value that does not read: a missing header, an unknown format, a block cut short. What was read before stays in the result.
   */
  [[nodiscard]] static QMap<quint8, QByteArray> newerBlocks( const QByteArray& newer_wire, bool* ok = nullptr );

  /** @brief The largest newerWire() kept: a newer sender's blocks past it are dropped, the message kept. */
  static constexpr int c_maxNewerWireBytes = 64 * 1024;

  /** @brief The plugin session invitation this message carries (WireFlag::PluginInvitation); invalid when it is not one. */
  [[nodiscard]] inline const PluginInvitation& pluginInvitation() const noexcept;
  /** @brief Sets pluginInvitation(). */
  inline void setPluginInvitation( const PluginInvitation& invitation );

  /** @brief The answer to a plugin session invitation this message carries (WireFlag::PluginInvitationAnswer); invalid when it is not one. */
  [[nodiscard]] inline const PluginInvitationAnswer& pluginInvitationAnswer() const noexcept;
  /** @brief Sets pluginInvitationAnswer(). */
  inline void setPluginInvitationAnswer( const PluginInvitationAnswer& answer );

  /** @brief The missed attempt this message carries (WireFlag::PluginMissedAttempt); invalid when it is not one. Never writtenHere on the wire. */
  [[nodiscard]] inline const PluginMissedAttempt& pluginMissedAttempt() const noexcept;
  /** @brief Sets pluginMissedAttempt(). */
  inline void setPluginMissedAttempt( const PluginMissedAttempt& attempt );

  /** @brief The poll this message carries (WireFlag::Poll); invalid when it is not one. The question is text(). */
  [[nodiscard]] inline const ChatPollBlock& poll() const noexcept;
  /** @brief Sets poll(). */
  inline void setPoll( const ChatPollBlock& poll );

  /** @brief How text() is read (WireFlag::TextFormat, absent for prose): prose, or code in the language its sender named. */
  [[nodiscard]] inline const ChatTextFormat& textFormat() const noexcept;
  /** @brief Sets textFormat(). */
  inline void setTextFormat( const ChatTextFormat& text_format );

  /**
   * @brief Who a group message calls with "@Name" (WireFlag::Mentions): ranges in text(), decided by its sender -- see ChatMention.
   *
   * Read from a peer, at most ChatMention::c_maxMentions are kept and one
   * whose range does not fit text() is dropped (ChatMention::fitsText()).
   */
  [[nodiscard]] inline const QList<ChatMention>& mentions() const noexcept;
  /** @brief Sets mentions(). */
  inline void setMentions( const QList<ChatMention>& mentions );

  /**
   * @brief When the sender last edited this message (WireFlag::EditedAt); invalid when it was never edited.
   *
   * Carried by a copy that leaves after an edit -- a copy still queued is
   * replaced by the edited one, a retry or a restart sends what the
   * message is now. Left invalid when no copy had reached anyone at the
   * edit: nobody saw the old text, so there is nothing to mark.
   */
  [[nodiscard]] inline const QDateTime& editedAt() const noexcept;
  /** @brief Sets editedAt(). */
  inline void setEditedAt( const QDateTime& edited_at );

  /**
   * @brief When the sender deleted this message for everyone (WireFlag::DeletedAt); invalid when it was not.
   *
   * **A retry after a deletion carries the placeholder, never the words**:
   * a copy that may have reached its recipient before the deletion is
   * still retried until it is acknowledged (only then does the deletion
   * itself follow), and what it carries then is the empty message with
   * this stamp -- a receiver that never had it stores the placeholder.
   */
  [[nodiscard]] inline const QDateTime& deletedAt() const noexcept;
  /** @brief Sets deletedAt(). */
  inline void setDeletedAt( const QDateTime& deleted_at );

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is malformed or of an unsupported version.
   * @return Reconstructed ChatMessagePayload; default-constructed on failure.
   */
  [[nodiscard]] static ChatMessagePayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

  /**
   * @brief The message uuid at the head of a serialized payload, read alone: null when bytes are too short or unreadable.
   *
   * **Deliberately the head only**: the outbox asks it of every queued chat message each time one is posted, and a
   * whole read (the text, the attachments' fields) for a uuid would cost a long queue its square.
   */
  [[nodiscard]] static QUuid messageUuidOf( const QByteArray& bytes );

private:
  QUuid m_messageUuid;
  QUuid m_groupUuid;
  QString m_text;
  QDateTime m_timestamp;
  bool m_isAutoResponse = false;
  ChatMessageAttachment m_attachment;

  QUuid m_replyToMessageUuid;
  QUuid m_replyToSenderUuid;
  QString m_replyToTextExcerpt;
  ChatMessageAttachment m_replyToAttachment;

  QUuid m_forwardedFromSenderUuid;
  QString m_forwardedFromSenderName;
  GroupInvitation m_invitation;
  GroupInvitationAnswer m_invitationAnswer;
  PluginInvitation m_pluginInvitation;
  PluginInvitationAnswer m_pluginInvitationAnswer;
  PluginMissedAttempt m_pluginMissedAttempt;
  ChatPollBlock m_poll;
  ChatTextFormat m_textFormat;
  QList<ChatMention> m_mentions;
  QDateTime m_editedAt;
  QDateTime m_deletedAt;
  QByteArray m_newerWire;
};

// Inline Functions

inline const QUuid& ChatMessagePayload::messageUuid() const noexcept { return m_messageUuid; }
inline void ChatMessagePayload::setMessageUuid( const QUuid& uuid ) noexcept { m_messageUuid = uuid; }

inline const QUuid& ChatMessagePayload::groupUuid() const noexcept { return m_groupUuid; }
inline void ChatMessagePayload::setGroupUuid( const QUuid& uuid ) noexcept { m_groupUuid = uuid; }

inline bool ChatMessagePayload::isGroupChat() const noexcept { return !m_groupUuid.isNull(); }

inline const QString& ChatMessagePayload::text() const noexcept { return m_text; }
inline void ChatMessagePayload::setText( const QString& text ) { m_text = text; }

inline const QDateTime& ChatMessagePayload::timestamp() const noexcept { return m_timestamp; }
inline void ChatMessagePayload::setTimestamp( const QDateTime& timestamp ) noexcept { m_timestamp = timestamp; }

inline bool ChatMessagePayload::isAutoResponse() const noexcept { return m_isAutoResponse; }
inline void ChatMessagePayload::setAutoResponse( bool is_auto_response ) noexcept { m_isAutoResponse = is_auto_response; }

inline const ChatMessageAttachment& ChatMessagePayload::attachment() const noexcept { return m_attachment; }
inline void ChatMessagePayload::setAttachment( const ChatMessageAttachment& attachment ) noexcept { m_attachment = attachment; }

inline void ChatMessagePayload::setReplyTo( const QUuid& reply_to_message_uuid, const QUuid& reply_to_sender_uuid, const QString& reply_to_text_excerpt,
                                            const ChatMessageAttachment& reply_to_attachment )
{
  m_replyToMessageUuid = reply_to_message_uuid;
  m_replyToSenderUuid = reply_to_sender_uuid;
  m_replyToTextExcerpt = reply_to_text_excerpt;
  m_replyToAttachment.fileName = reply_to_attachment.fileName;
  m_replyToAttachment.isVoiceMessage = reply_to_attachment.isVoiceMessage;
  m_replyToAttachment.durationMs = reply_to_attachment.durationMs;
}
inline const QUuid& ChatMessagePayload::replyToMessageUuid() const noexcept { return m_replyToMessageUuid; }
inline const QUuid& ChatMessagePayload::replyToSenderUuid() const noexcept { return m_replyToSenderUuid; }
inline const QString& ChatMessagePayload::replyToTextExcerpt() const noexcept { return m_replyToTextExcerpt; }
inline const ChatMessageAttachment& ChatMessagePayload::replyToAttachment() const noexcept { return m_replyToAttachment; }
inline bool ChatMessagePayload::isReply() const noexcept { return !m_replyToMessageUuid.isNull(); }

inline void ChatMessagePayload::setForwardedFrom( const QUuid& forwarded_from_sender_uuid, const QString& forwarded_from_sender_name )
{
  m_forwardedFromSenderUuid = forwarded_from_sender_uuid;
  m_forwardedFromSenderName = forwarded_from_sender_name;
}
inline const QUuid& ChatMessagePayload::forwardedFromSenderUuid() const noexcept { return m_forwardedFromSenderUuid; }
inline const QString& ChatMessagePayload::forwardedFromSenderName() const noexcept { return m_forwardedFromSenderName; }
inline bool ChatMessagePayload::isForwarded() const noexcept { return !m_forwardedFromSenderUuid.isNull(); }
inline const GroupInvitation& ChatMessagePayload::invitation() const noexcept { return m_invitation; }
inline void ChatMessagePayload::setInvitation( const GroupInvitation& invitation ) { m_invitation = invitation; }
inline const GroupInvitationAnswer& ChatMessagePayload::invitationAnswer() const noexcept { return m_invitationAnswer; }
inline void ChatMessagePayload::setInvitationAnswer( const GroupInvitationAnswer& answer ) { m_invitationAnswer = answer; }
inline const PluginInvitation& ChatMessagePayload::pluginInvitation() const noexcept { return m_pluginInvitation; }
inline void ChatMessagePayload::setPluginInvitation( const PluginInvitation& invitation ) { m_pluginInvitation = invitation; }
inline const PluginInvitationAnswer& ChatMessagePayload::pluginInvitationAnswer() const noexcept { return m_pluginInvitationAnswer; }
inline void ChatMessagePayload::setPluginInvitationAnswer( const PluginInvitationAnswer& answer ) { m_pluginInvitationAnswer = answer; }
inline const PluginMissedAttempt& ChatMessagePayload::pluginMissedAttempt() const noexcept { return m_pluginMissedAttempt; }
inline void ChatMessagePayload::setPluginMissedAttempt( const PluginMissedAttempt& attempt ) { m_pluginMissedAttempt = attempt; }
inline const ChatPollBlock& ChatMessagePayload::poll() const noexcept { return m_poll; }
inline void ChatMessagePayload::setPoll( const ChatPollBlock& poll ) { m_poll = poll; }
inline const ChatTextFormat& ChatMessagePayload::textFormat() const noexcept { return m_textFormat; }
inline void ChatMessagePayload::setTextFormat( const ChatTextFormat& text_format ) { m_textFormat = text_format; }
inline const QList<ChatMention>& ChatMessagePayload::mentions() const noexcept { return m_mentions; }
inline void ChatMessagePayload::setMentions( const QList<ChatMention>& mentions ) { m_mentions = mentions; }

inline const QDateTime& ChatMessagePayload::editedAt() const noexcept { return m_editedAt; }
inline void ChatMessagePayload::setEditedAt( const QDateTime& edited_at ) { m_editedAt = edited_at; }
inline const QDateTime& ChatMessagePayload::deletedAt() const noexcept { return m_deletedAt; }

inline const QByteArray& ChatMessagePayload::newerWire() const noexcept { return m_newerWire; }
inline void ChatMessagePayload::setDeletedAt( const QDateTime& deleted_at ) { m_deletedAt = deleted_at; }

Q_DECLARE_METATYPE( ChatMessagePayload )

#endif // MM_CHATMESSAGEPAYLOAD_H
