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

#ifndef MM_CHAT_MESSAGE_H
#define MM_CHAT_MESSAGE_H

#include "ChatMention.h"
#include "ChatMessageAttachment.h"
#include "ChatMessageReaction.h"
#include "ChatPoll.h"
#include "ChatTextFormat.h"
#include "ChatMessagePublicSender.h"
#include "DefaultChatPreview.h"
#include "GroupInvitation.h"
#include "GroupInvitationAnswer.h"
#include "PluginInvitation.h"
#include "PluginInvitationAnswer.h"
#include "PluginMissedAttempt.h"
#include "CoreTypes.h"
#include "VNumberSet.h"

#include <QObject>
#include <QDateTime>
#include <QHash>
#include <QJsonObject>
#include <QJsonArray>
#include <QList>
#include <QMetaType>
#include <QString>
#include <QUuid>

#include <optional>


/**
 * @class ChatMessage
 * @brief Domain entity representing a high-level chat message within BeeBEEP.
 *
 * Integrated with Qt Meta-Object System (Q_GADGET) for safe cross-thread
 * signals and slots. Tracks local numeric identifiers (VNumber), global UUIDs,
 * message payload, and individual recipient delivery/read receipts.
 */
class ChatMessage
{
  Q_GADGET

public:
  /**
   * @enum ReceiptState
   * @brief Delivery and read status for an individual recipient.
   */
  enum class ReceiptState : uint8_t {
    Pending         = 0, /**< Queued locally / Awaiting transmission. */
    Sent            = 1, /**< Dispatched to transport socket. */
    Delivered       = 2, /**< Delivery confirmed by remote peer (Network ACK). */
    Read            = 3, /**< Read confirmation received (Application ACK). */
    Failed          = 4, /**< Transmission or routing failure. */
    NumReceiptStates     /**< Sentinel one past the last real state; deliberately no explicit value so it always auto-tracks however many are listed above. Never itself a real state -- used only to range-check a value read back from the database's `message_receipts.state`. */
  };
  Q_ENUM( ReceiptState )

  /**
   * @struct RecipientInfo
   * @brief Tracks the delivery lifecycle state and timestamps for a single recipient.
   */
  struct RecipientInfo {
    VNumber recipientId{ ID_INVALID };
    ReceiptState state{ ReceiptState::Pending };
    QDateTime deliveryTimestamp;
    QDateTime readTimestamp;
  };

  /** @brief Constructs an empty ChatMessage instance. */
  ChatMessage() = default;

  // Rule of Zero/Five: Default copy, move, and destructors
  ChatMessage( const ChatMessage& ) = default;
  ChatMessage( ChatMessage&& ) noexcept = default;
  ChatMessage& operator=( const ChatMessage& ) = default;
  ChatMessage& operator=( ChatMessage&& ) noexcept = default;
  ~ChatMessage() = default;

  /**
   * @brief Compares two ChatMessage objects for equality based on their global UUID.
   * @param other The ChatMessage instance to compare against.
   * @return true if both messages share the same non-null message UUID.
   */
  [[nodiscard]] inline bool operator==( const ChatMessage& other ) const noexcept;

  /**
   * @brief Compares two ChatMessage objects for inequality based on their global UUID.
   * @param other The ChatMessage instance to compare against.
   * @return true if the messages don't share the same non-null message UUID.
   */
  [[nodiscard]] inline bool operator!=( const ChatMessage& other ) const noexcept;

  /**
   * @brief Checks if the message is valid.
   * @return true if the message has a non-null UUID.
   */
  [[nodiscard]] inline bool isValid() const noexcept;

  // Primary Identifiers

  /**
   * @brief Returns local database primary key or numeric ID.
   * @return Numeric identifier of type VNumber.
   */
  [[nodiscard]] inline VNumber id() const noexcept;

  /**
   * @brief Sets local database primary key.
   * @param id Numeric identifier of type VNumber.
   */
  inline void setId( VNumber id ) noexcept;

  /**
   * @brief Returns globally unique message UUID.
   * @return Const reference to QUuid.
   */
  [[nodiscard]] inline const QUuid& messageUuid() const noexcept;

  /**
   * @brief Sets globally unique message UUID.
   * @param id Globally unique QUuid.
   */
  inline void setMessageUuid( const QUuid& id ) noexcept;

  /**
   * @brief Returns the target Group's local VNumber (a private chat, a custom group, or the default group).
   * @return Target VNumber identifier.
   */
  [[nodiscard]] inline VNumber groupId() const noexcept;

  /**
   * @brief Sets the target Group's local VNumber.
   * @param id Target group VNumber.
   */
  inline void setGroupId( VNumber id ) noexcept;

  /**
   * @brief Returns sender user's local VNumber.
   * @return Sender VNumber identifier.
   */
  [[nodiscard]] inline VNumber senderId() const noexcept;

  /**
   * @brief Sets sender user's local VNumber.
   * @param id Sender VNumber identifier.
   */
  inline void setSenderId( VNumber id ) noexcept;

  // Content & Timestamps

  /**
   * @brief Returns decoded UTF-8 text payload.
   * @return Const reference to QString content.
   */
  [[nodiscard]] inline const QString& text() const noexcept;

  /**
   * @brief Sets text payload content.
   * @param text Text string payload.
   */
  inline void setText( const QString& text );

  /**
   * @brief Returns message creation timestamp (UTC).
   * @return Const reference to QDateTime timestamp.
   */
  [[nodiscard]] inline const QDateTime& timestamp() const noexcept;

  /**
   * @brief Sets message creation timestamp.
   * @param dt QDateTime creation timestamp.
   */
  inline void setTimestamp( const QDateTime& dt );

  /**
   * @brief Checks whether this message was generated automatically by its sender's own client, not typed by a human.
   *
   * Set on the receiving/rejecting side's own outgoing reply when a stray
   * message arrives from a user no longer a member of the target
   * CustomGroup (see Core::onChatMessageReceived()) -- surfaced to the UI
   * (MessageBubble.qml) as a suffix on the sender's name, not a distinct
   * bubble layout.
   * @return True if this is an automatic reply.
   */
  [[nodiscard]] inline bool isAutoResponse() const noexcept;

  /**
   * @brief Sets whether this message was generated automatically by its sender's own client.
   * @param is_auto_response True if this is an automatic reply.
   */
  inline void setAutoResponse( bool is_auto_response ) noexcept;

  /**
   * @brief Checks whether the local user has personally starred this message.
   *
   * **A personal star, local-only, never on the wire**
   * (`ChatMessagePayload` never carries this): deliberately distinct
   * from the legacy codebase's `Message::Flag::Important` (sender-set at
   * compose time, shown to *every* recipient), which is being rebuilt
   * later under the separate name "Urgente" instead. Still persisted,
   * like any other per-installation fact about this message (a personal
   * star is expected to survive a restart) -- in its own database column,
   * outside the JSON of toJsonObject().
   * @return True if this installation's own local user has starred it.
   */
  [[nodiscard]] inline bool isImportant() const noexcept;

  /** @brief Sets whether the local user has personally starred this message -- see isImportant()'s own doc comment. */
  inline void setImportant( bool is_important ) noexcept;

  /**
   * @brief Checks whether the local user has ever started playing this voice note.
   *
   * **Local-only, never on the wire**, persisted in its own database
   * column exactly like isImportant(): it is this
   * installation's own "have I listened to it" fact, not a listen receipt
   * the sender gets told about. Set on the first playback start, never
   * cleared again -- drives the voice bubble's mic badge color.
   * Meaningless unless attachment().isVoiceMessage.
   * @return True once the local user has started playing it.
   */
  [[nodiscard]] inline bool isVoicePlayed() const noexcept;

  /** @brief Sets whether the local user has started playing this voice note -- see isVoicePlayed()'s own doc comment. */
  inline void setVoicePlayed( bool is_voice_played ) noexcept;

  /**
   * @brief What this installation knows of the call this ringing invitation started: nullopt, -1 or its length.
   *
   * A column of this installation's database, never on the wire nor in the
   * payload: the call's card reads it once the session's record is gone (a
   * restart). **Three states**: nullopt, no call started here; -1
   * (c_callInterrupted), started and never closed -- BeeBEEP stopped during
   * it; 0 or more, the length in milliseconds, written when it ended. A
   * later save never lowers it.
   */
  [[nodiscard]] inline std::optional<qint64> callLengthMsecs() const noexcept;

  /** @brief Sets what is known of the call -- see callLengthMsecs()'s own doc comment. */
  inline void setCallLengthMsecs( std::optional<qint64> msecs ) noexcept;

  /** @brief callLengthMsecs()'s "started here, never closed". */
  static constexpr qint64 c_callInterrupted = -1;

  /**
   * @brief Checks whether this copy of the message exists only in memory, not yet written to beebeep.db.
   *
   * **Deliberately never touched by toJsonObject()/fromJsonObject(), and
   * never carried by ChatMessagePayload on the wire** -- unlike
   * isAutoResponse(), this is a purely local, per-installation fact about
   * *this* copy's own persistence state, never something the sender
   * decided or a peer could meaningfully be told. A message is only ever
   * saved once it stops being temporary, so there is nothing to round-trip:
   * the absence of a stored value already means false. Set by
   * Core::onChatMessageSaved() when a save had to be deferred for lack of
   * disk space (see DatabaseMain), cleared once a later retry actually
   * persists it. Not to be confused with isPersistent() (a permanent,
   * construction-time decision that a copy is never saved at all,
   * regardless of disk space) -- this flag always expects to eventually
   * flip to false once a retry lands.
   * @return True if this copy has not been durably saved yet.
   */
  [[nodiscard]] inline bool isTemporary() const noexcept;

  /**
   * @brief Sets whether this copy exists only in memory -- see isTemporary()'s own doc comment.
   * @param is_temporary True if not yet durably saved.
   */
  inline void setTemporary( bool is_temporary ) noexcept;

  /**
   * @brief Checks whether this message is meant to ever be written to beebeep.db at all.
   *
   * **Deliberately never touched by toJsonObject()/fromJsonObject()** --
   * a message loaded back from disk was, by definition, persisted, so
   * storing this fact there would be pure redundancy; the absence of a
   * stored value already means true (the member's own default). Unlike
   * isTemporary() (a transient "not yet" pending a low-disk-space retry,
   * always expected to resolve to a real save eventually), this is a
   * permanent classification decided once, at construction, for a copy
   * that must never enter the save pipeline in the first place -- the
   * seam a locally-synthesized, never-persisted notification (e.g. "user
   * joined the group", surfaced as an ordinary ChatMessage so it renders
   * inline in the conversation like any other row) is expected to use.
   * Checked before ever emitting chatMessageAdded()'s own save request
   * (see ServiceHost::wireCoreAndDatabase()) -- a caller constructing a
   * non-persistent copy is otherwise free to treat it exactly like any
   * other ChatMessage.
   * @return True if this message should be saved to beebeep.db (the default).
   */
  [[nodiscard]] inline bool isPersistent() const noexcept;

  /**
   * @brief Sets whether this message is meant to ever be written to beebeep.db -- see isPersistent()'s own doc comment.
   * @param is_persistent False to permanently exclude this copy from the save pipeline.
   */
  inline void setPersistent( bool is_persistent ) noexcept;

  /**
   * @brief Checks whether this is a line BeeBEEP itself wrote into a chat -- the upgrade nudge, "a message ... was not delivered".
   *
   * **Runtime only, like isPersistent() false**: never on the wire, never
   * in toJsonObject()/fromJsonObject(), never saved, never counted unread.
   * Core keeps such lines per chat for the run (Core::systemLines()) and
   * announces each through Core::chatSystemLineAdded(), never
   * chatMessageAdded(); the chat shows it as a centred grey line, no bubble.
   * @return True for a system line.
   */
  [[nodiscard]] inline bool isSystemLine() const noexcept;

  /** @brief Marks this copy as a system line -- see isSystemLine(). */
  inline void setSystemLine( bool is_system_line ) noexcept;

  /**
   * @brief Returns the file, if any, carried by this message -- see ChatMessageAttachment's own doc comment.
   * @return Const reference to the attachment; an empty fileName means no attachment.
   */
  [[nodiscard]] inline const ChatMessageAttachment& attachment() const noexcept;

  /**
   * @brief Sets the file carried by this message.
   * @param attachment The attachment; pass a default-constructed one to remove it.
   */
  inline void setAttachment( const ChatMessageAttachment& attachment );

  /**
   * @brief Checks whether this message carries a file attachment.
   * @return True if attachment().fileName is non-empty.
   */
  [[nodiscard]] inline bool hasAttachment() const noexcept;

  // Reply-to -- a denormalized snapshot of the original message, baked in
  // at send time, not a live foreign-key lookup: ChatMessageListModel only
  // ever holds one page of history, so a live lookup would silently fail
  // to render the quote for anything scrolled out of the loaded page, and
  // a snapshot survives the replied-to message later being deleted or
  // never having been paged in at all on the replying side. All three
  // fields are empty/null together for an ordinary, non-reply message --
  // isReply() is the single source of truth for which case this is.

  /** @brief Returns the original message's own uuid, or a null QUuid if this message isn't a reply. */
  [[nodiscard]] inline const QUuid& replyToMessageUuid() const noexcept;

  /** @brief Sets the original message's own uuid -- pass a null QUuid to clear the reply-to reference entirely. */
  inline void setReplyToMessageUuid( const QUuid& message_uuid ) noexcept;

  /** @brief Returns the original message's own sender, as a local VNumber; ID_INVALID if this message isn't a reply, or if its sender was nobody known here when it arrived (replyToSenderUuid() then names them). */
  [[nodiscard]] inline VNumber replyToSenderId() const noexcept;

  /** @brief Sets the original message's own sender. */
  inline void setReplyToSenderId( VNumber sender_id ) noexcept;

  /**
   * @brief The quoted sender's uuid when it named nobody known here at arrival; null otherwise (replyToSenderId() holds them).
   *
   * **Deliberately a uuid, never a row made for it**: a peer names any uuid
   * it likes in a reply, and a row per uuid would let it fill the user
   * table. Every later read resolves it, never mints: a person met later
   * under that uuid is drawn by name from then on.
   */
  [[nodiscard]] inline const QUuid& replyToSenderUuid() const noexcept;

  /** @brief Sets the quoted sender's uuid kept beside an ID_INVALID replyToSenderId(). */
  inline void setReplyToSenderUuid( const QUuid& sender_uuid ) noexcept;

  /** @brief Returns a short, client-truncated snapshot of the original message's own text, taken at send time. Empty if this message isn't a reply. */
  [[nodiscard]] inline const QString& replyToTextExcerpt() const noexcept;

  /** @brief Sets the original message's own text excerpt. */
  inline void setReplyToTextExcerpt( const QString& text_excerpt );

  /**
   * @brief Returns a snapshot of the original message's own attachment -- only fileName, isVoiceMessage and durationMs are carried; an empty fileName if it had none or this message isn't a reply.
   *
   * What lets a reply to a voice note or a file quote something instead of
   * an empty line (its text excerpt is empty): each installation words it
   * in its own language (ChatMessagePreview::quotedAttachmentText()), so
   * the wire carries the facts, never the sender's translated text.
   */
  [[nodiscard]] inline const ChatMessageAttachment& replyToAttachment() const noexcept;

  /** @brief Sets the original message's own attachment snapshot (see replyToAttachment()). */
  inline void setReplyToAttachment( const ChatMessageAttachment& attachment );

  /** @brief Checks whether this message is a reply to another one. @return True if replyToMessageUuid() is non-null. */
  [[nodiscard]] inline bool isReply() const noexcept;

  // Forward -- text-only for this pass, another denormalized snapshot
  // baked in at send time: the receiving installation may never have
  // heard of the original sender at all, so a live lookup alone isn't
  // enough. No separate isForwarded bool -- a non-ID_INVALID
  // forwardedFromSenderId already means "forwarded", same convention
  // isReply() uses for replyToMessageUuid().

  /** @brief Returns the original message's own sender, as a local VNumber; ID_INVALID if this message isn't forwarded, or if its original sender was nobody known here when it arrived (forwardedFromSenderUuid() then names them). */
  [[nodiscard]] inline VNumber forwardedFromSenderId() const noexcept;

  /** @brief Sets the original message's own sender -- pass ID_INVALID to clear the forwarded-from reference entirely. */
  inline void setForwardedFromSenderId( VNumber sender_id ) noexcept;

  /** @brief Returns the original sender's own display name, snapshotted at forward time -- the fallback for a sender this installation has never actually met (a live lookup, like senderDisplayName's own resolution elsewhere, would show nothing for them). Empty if this message isn't forwarded. */
  [[nodiscard]] inline const QString& forwardedFromSenderName() const noexcept;

  /** @brief Sets the original sender's own display name snapshot. */
  inline void setForwardedFromSenderName( const QString& sender_name );

  /** @brief The original sender's uuid when it named nobody known here at arrival; null otherwise. Resolved at every read, never minted: see replyToSenderUuid(). */
  [[nodiscard]] inline const QUuid& forwardedFromSenderUuid() const noexcept;

  /** @brief Sets the original sender's uuid kept beside an ID_INVALID forwardedFromSenderId(). */
  inline void setForwardedFromSenderUuid( const QUuid& sender_uuid ) noexcept;

  /** @brief Checks whether this message was forwarded from another one. @return True if forwardedFromSenderId() is not ID_INVALID or forwardedFromSenderUuid() is not null. */
  [[nodiscard]] inline bool isForwarded() const noexcept;

  /** @brief The group invitation this message carries, if it is one; invalid otherwise. **Its presence is the message's kind**. */
  [[nodiscard]] inline const GroupInvitation& invitation() const noexcept;
  /** @brief Sets invitation(). */
  inline void setInvitation( const GroupInvitation& invitation );
  /** @brief True when this message is a group invitation. */
  [[nodiscard]] inline bool isInvitation() const noexcept;

  /** @brief The answer to a group invitation this message carries, if it is one; invalid otherwise. **Its presence is the message's kind**. */
  [[nodiscard]] inline const GroupInvitationAnswer& invitationAnswer() const noexcept;
  /** @brief Sets invitationAnswer(). */
  inline void setInvitationAnswer( const GroupInvitationAnswer& answer );
  /** @brief True when this message answers a group invitation (accept, decline, no longer valid). */
  [[nodiscard]] inline bool isInvitationAnswer() const noexcept;

  /** @brief The plugin session invitation this message carries, if it is one; invalid otherwise. **Its presence is the message's kind**, as the group invitation's. */
  [[nodiscard]] inline const PluginInvitation& pluginInvitation() const noexcept;
  /** @brief Sets pluginInvitation(). */
  inline void setPluginInvitation( const PluginInvitation& invitation );
  /** @brief True when this message invites its recipient into a plugin session. */
  [[nodiscard]] inline bool isPluginInvitation() const noexcept;

  /** @brief The answer to a plugin session invitation this message carries, if it is one; invalid otherwise. */
  [[nodiscard]] inline const PluginInvitationAnswer& pluginInvitationAnswer() const noexcept;
  /** @brief Sets pluginInvitationAnswer(). */
  inline void setPluginInvitationAnswer( const PluginInvitationAnswer& answer );
  /** @brief True when this message answers a plugin session invitation (accept, decline, busy, unavailable). */
  [[nodiscard]] inline bool isPluginInvitationAnswer() const noexcept;

  /**
   * @brief The missed attempt this message carries, if it is one; invalid otherwise.
   *
   * **The sender is who tried, not who wrote**: a block writtenHere is the
   * invitee's own host's, saved with the inviter as its sender so that the
   * chat, the unread count and the notification treat it as the inviter's
   * one row -- and never leaves this device (isWrittenHere()).
   */
  [[nodiscard]] inline const PluginMissedAttempt& pluginMissedAttempt() const noexcept;
  /** @brief Sets pluginMissedAttempt(). */
  inline void setPluginMissedAttempt( const PluginMissedAttempt& attempt );
  /** @brief True when this message says that someone tried to reach its reader through a mode that rings, and missed. */
  [[nodiscard]] inline bool isPluginMissedAttempt() const noexcept;
  /** @brief True for a row this device wrote for itself with another user as its sender: never sent, forwarded, quoted or acknowledged -- a missed attempt written here, a room's preview. */
  [[nodiscard]] inline bool isWrittenHere() const noexcept;

  /**
   * @brief The poll this message carries, if it is one; invalid otherwise. **Its presence is the message's kind**, as the invitation's.
   *
   * The question is the message's own text(). Kept in toJsonObject()
   * ("poll"), votes and closing included; the local user's own vote still
   * owed to someone has outbox rows of its own.
   */
  [[nodiscard]] inline const ChatPoll& poll() const noexcept;
  /** @brief Sets poll(). */
  inline void setPoll( const ChatPoll& poll );
  /** @brief True when this message is a poll. */
  [[nodiscard]] inline bool isPoll() const noexcept;

  /**
   * @brief How text() is read: as prose, or as code shown as it is in the language its sender named -- see ChatTextFormat.
   *
   * Kept in toJsonObject() ("textKind" and "language", absent for prose),
   * so a row written before the kind existed reads as prose. Its edit
   * keeps it: a code message stays code.
   */
  [[nodiscard]] inline const ChatTextFormat& textFormat() const noexcept;
  /** @brief Sets textFormat(). */
  inline void setTextFormat( const ChatTextFormat& text_format );
  /**
   * @brief A newer sender's blocks this build does not know, as ChatMessagePayload::newerWire() kept them; empty almost always.
   *
   * Stored with the row (JSON `newerWire`, base64) so a later BeeBEEP reads
   * them back after an upgrade. **Belongs to the message as it came**: no
   * edit, vote, close or reaction touches it, a forward never carries it,
   * and a deletion for everyone clears it with the rest of the content.
   */
  [[nodiscard]] inline const QByteArray& newerWire() const noexcept;
  /** @brief Sets newerWire(). */
  inline void setNewerWire( const QByteArray& newer_wire );
  /** @brief True when text() is source code. */
  [[nodiscard]] inline bool isCode() const noexcept;

  /**
   * @brief In BEEP, what a message sent to it that it does not take was, and where the whole of it is kept; invalid on every other row.
   *
   * The room's row of such a message is written here (isWrittenHere()):
   * its text the first characters, never sent or acknowledged -- see
   * SmartDefaultChatPlacement. Kept in toJsonObject() ("defaultChatPreview").
   */
  [[nodiscard]] inline const DefaultChatPreview& defaultChatPreview() const noexcept;
  /** @brief Sets defaultChatPreview(). */
  inline void setDefaultChatPreview( const DefaultChatPreview& preview );
  /** @brief True for BEEP's preview of a message kept whole in its sender's private chat. */
  [[nodiscard]] inline bool isDefaultChatPreview() const noexcept;

  /**
   * @brief True for a message its sender sent to BEEP, kept here whole in the private chat with them because the room does not take it.
   *
   * Local, never on the wire: the bubble says it ("Laura - sent to BEEP"),
   * so a reply there is known to reach the sender alone. Kept in
   * toJsonObject() ("sentToEveryone", absent when false).
   */
  [[nodiscard]] inline bool isSentToEveryone() const noexcept;
  /** @brief Sets isSentToEveryone(). */
  inline void setSentToEveryone( bool sent_to_everyone ) noexcept;

  /**
   * @brief The 4-byte id a narrow link carries for this private message; none for a message no such id names.
   *
   * On a message the local user sent: taken at compose from the
   * recipient's own counter, messageUuid() derived from it and the pair's
   * keys (CompactMessageUuid::fromLocal()), so the recipient derives the
   * same uuid from the id alone. On one received over the mesh: the id it
   * carried, which the ack names back. Local, never on the LAN's wire;
   * kept in toJsonObject() ("compactId", absent when none).
   */
  [[nodiscard]] inline const std::optional<quint32>& compactId() const noexcept;
  /** @brief Sets compactId(). */
  inline void setCompactId( quint32 compact_id ) noexcept;

  /**
   * @brief True for a received message that came over the Bluetooth mesh, not over a Message link.
   *
   * Shown as a mark under the bubble: edits, reactions and files do not
   * travel that way. Kept in toJsonObject() ("link": "mesh", absent for a
   * Message link); a "link" this build does not know reads as false.
   */
  [[nodiscard]] inline bool isOverMesh() const noexcept;
  /** @brief Sets isOverMesh(). */
  inline void setOverMesh( bool over_mesh ) noexcept;

  /**
   * @brief Who wrote a BEEP row no user did, as its packet said: set exactly when senderId() is ID_PUBLIC_SENDER.
   *
   * Local, never on the LAN's wire; kept in toJsonObject() ("publicSender",
   * absent when none). A row with a User sender has none: its origin is
   * read live from the User.
   */
  [[nodiscard]] inline const ChatMessagePublicSender& publicSender() const noexcept;
  /** @brief Sets publicSender(). */
  inline void setPublicSender( const ChatMessagePublicSender& sender );
  /** @brief Whether publicSender() names one (its key whole). */
  [[nodiscard]] inline bool hasPublicSender() const noexcept;

  /**
   * @brief Whether this BEEP row is a call for help (a PublicUrgent envelope), a stranger's or a contact's: shown apart.
   *
   * Local; kept in toJsonObject() ("callForHelp", absent when false).
   */
  [[nodiscard]] inline bool isCallForHelp() const noexcept;
  /** @brief Sets isCallForHelp(). */
  inline void setCallForHelp( bool call_for_help ) noexcept;

  /**
   * @brief True for a received row that raises no notification and no sound, only the unread count: a BEEP older than
   * publicNotifyMaxAgeSecs by its signed sent time, as the square's history serves one.
   *
   * Decided by Core once, at arrival, and only with a trusted clock. **Memory only**: never in toJsonObject() nor in
   * the database -- the row is history once read, so nothing later asks again.
   */
  [[nodiscard]] inline bool arrivesQuietly() const noexcept;
  /** @brief Sets arrivesQuietly(). */
  inline void setArrivesQuietly( bool arrives_quietly ) noexcept;

  /**
   * @brief Who this group message calls with "@Name": ranges in text(), as its sender decided them -- see ChatMention.
   *
   * Always empty outside a group: Core drops what a message of the room or
   * of a private chat carries. Kept in toJsonObject() ("mentions", absent
   * when empty).
   */
  [[nodiscard]] inline const QList<ChatMention>& mentions() const noexcept;
  /** @brief Sets mentions(). */
  inline void setMentions( const QList<ChatMention>& mentions );

  /**
   * @brief Whether this received group message calls the local user: a mention of them, an "@all", or a reply to one of their messages.
   *
   * Decided by Core once, at arrival; never true for the local user's own
   * message. **A column of its own, never in toJsonObject()**: the unread
   * mention counts are read from it without decrypting anything.
   */
  [[nodiscard]] inline bool mentionsMe() const noexcept;
  /** @brief Sets mentionsMe(). */
  inline void setMentionsMe( bool mentions_me ) noexcept;

  // Edit and delete for everyone -- the sender's own changes to a message
  // already sent, applied on every copy. Both times are columns of the
  // message's row, never in toJsonObject(); the text an edit replaced is
  // kept nowhere.

  /**
   * @brief When the sender last changed this message's text; invalid when it was never edited.
   *
   * **The edit's stamp, last writer wins**: minted by LastWriterStamp on the
   * sender's clock and compared only with another stamp of the same
   * message, never placed in the conversation -- timestamp() stays the
   * creation time, and the bubble shows "edited" beside it.
   */
  [[nodiscard]] inline const QDateTime& editedAt() const noexcept;
  /** @brief Sets editedAt(). */
  inline void setEditedAt( const QDateTime& edited_at );
  /** @brief True when the message was edited and not deleted since. */
  [[nodiscard]] inline bool isEdited() const noexcept;

  /**
   * @brief When the sender's latest change -- the edit, or the deletion once deleted -- is shown to have happened, on this installation's clock: information only, the Info screen's "Edited" or "Deleted".
   *
   * **Never an order, never compared between peers**: editedAt() and
   * deletedAt() are the sender's stamps (what orders two edits, what an
   * acknowledgment names); this is where the change's time falls on this
   * machine, placed the way a received message is
   * (SmartChatMessagePlacement::placeChange()) and never before timestamp().
   * Our own change's is its stamp. One field for both: a deletion ends the
   * edit. A column of its own, never in toJsonObject(); invalid when the
   * message was never changed.
   */
  [[nodiscard]] inline const QDateTime& changeShownAt() const noexcept;
  /** @brief Sets changeShownAt(). */
  inline void setChangeShownAt( const QDateTime& change_shown_at );

  /**
   * @brief When the sender deleted this message for everyone; invalid when it was not.
   *
   * A deleted message keeps its row, its place and its time (a reply to
   * it still reads in context) but none of what its sender wrote -- see
   * markDeletedForEveryone().
   */
  [[nodiscard]] inline const QDateTime& deletedAt() const noexcept;
  /** @brief Sets deletedAt() alone, nothing else -- what the database reads back; markDeletedForEveryone() is the change itself. */
  inline void setDeletedAt( const QDateTime& deleted_at );
  /** @brief True when the sender deleted this message for everyone. */
  [[nodiscard]] inline bool isDeleted() const noexcept;

  /**
   * @brief Whether the attachment is a photo or a video: not a voice note, its MIME type an image or a video one, or -- a 5.x sender gives none -- its file name says so.
   *
   * What the chat groups into an album; false once deleted for everyone
   * (the attachment is gone), see wasPhotoOrVideo().
   */
  [[nodiscard]] bool hasPhotoOrVideo() const;

  /**
   * @brief Whether the attachment is a video: not a voice note, its MIME type a video one, or -- a 5.x sender gives none -- its file name says so.
   *
   * What an album counts as a video and marks with a play sign; the same
   * reading of the attachment as hasPhotoOrVideo().
   */
  [[nodiscard]] bool isVideo() const;

  /**
   * @brief Whether this message, deleted for everyone, was a photo or a video: the one fact of its content its placeholder keeps.
   *
   * **Deliberately kept, alone**: a photo deleted from an album simply
   * disappears from it, as WhatsApp, while a deleted text keeps its line --
   * and once emptied the two look alike. Set by markDeletedForEveryone()
   * on each side from the copy it holds (nothing on the wire), stored in
   * the message's JSON; the MIME type, name and content still go.
   */
  [[nodiscard]] inline bool wasPhotoOrVideo() const noexcept;

  /**
   * @brief Deletes this copy's content for everyone: what its sender wrote is gone, the placeholder is what stays.
   *
   * **Emptied, not flagged**: the text, the mentions, the attachment's
   * description, the reply and forward snapshots, the invitations, the
   * poll, the text's kind, the reactions, the star and the edit stamp are cleared; uuid, chat,
   * sender, creation time and receipts stay, so the row keeps its place
   * and a late duplicate of the original finds the uuid and changes
   * nothing. wasPhotoOrVideo() is noted first, and never unset: a copy
   * emptied already keeps what it had.
   * @param deleted_at The deletion's stamp, on the sender's clock.
   */
  void markDeletedForEveryone( const QDateTime& deleted_at );

  /**
   * @brief Whether the message this reply quotes was deleted for everyone: the quote then says so and holds no excerpt.
   *
   * Kept in toJsonObject() ("replyTo"/"deleted", absent when false): the
   * excerpt is the replier's snapshot of someone else's words, so a real
   * deletion blanks it in every reply that quotes them.
   */
  [[nodiscard]] inline bool isReplyToDeleted() const noexcept;
  /** @brief Marks the quoted message deleted and blanks the quote's excerpt and attachment snapshot. */
  void markReplyToDeleted();

  /**
   * @brief Who still has to be told about the sender's latest change to this own message (its edit, or its deletion once deleted).
   *
   * **One set, its kind from the message**: a deletion replaces an edit
   * still owed to the same recipient and a newer edit an older one, so the
   * set always means "the message as it is now" -- deleted when
   * isDeleted(), else edited. A recipient leaves it on the receiver's
   * acknowledgment, never at the socket. Persisted with the message in
   * rows of its own, re-queued at start; empty on every received copy.
   */
  [[nodiscard]] inline const VNumberSet& pendingChangeRecipientIds() const noexcept;
  /** @brief Sets pendingChangeRecipientIds(). */
  inline void setPendingChangeRecipientIds( const VNumberSet& recipient_ids );

  // Reactions -- one ChatMessageReaction per reactor, keyed by their
  // local VNumber (resolveOrMintUserId()'d already, same as senderId()).
  // Persisted by the database in rows of their own (never in
  // toJsonObject()), never carried by ChatMessagePayload: a reaction is its own
  // Message::Type::ChatMessageReaction on the wire.

  /**
   * @brief Sets (or replaces) reactor_id's own reaction on this message, last-write-wins on timestamp.
   *
   * **Deliberately ignores an older write**: two reactions from the same
   * reactor can reach this installation out of order (a direct link and a
   * relay hop, or a restart re-queue racing a fresh send), so a stored
   * entry with a newer timestamp always wins over the one being applied.
   * An equal timestamp still applies (a same-instant replace is the
   * caller's own later intent, e.g. a local toggle within one tick).
   * @param reactor_id The reacting user, as a local VNumber.
   * @param emoji The reaction; see ChatMessageReaction::isValidEmoji() -- not validated here, the boundary (Core) does that.
   * @param timestamp When the reaction was made (UTC).
   * @return True if the stored state actually changed.
   */
  bool setReaction( VNumber reactor_id, const QString& emoji, const QDateTime& timestamp );

  /**
   * @brief Removes reactor_id's own reaction, if any and if not newer than timestamp -- the same last-write-wins rule as setReaction().
   * @param reactor_id The reacting user.
   * @param timestamp When the removal was made (UTC).
   * @return True if a reaction was actually removed.
   */
  bool removeReaction( VNumber reactor_id, const QDateTime& timestamp );

  /**
   * @brief Sets the sender-side "still to be told" recipient set on reactor_id's own entry -- see ChatMessageReaction::pendingRecipientIds.
   * @param reactor_id The reacting user; in practice always ID_LOCAL_USER.
   * @param pending_recipient_ids Who has not yet been sent this reaction.
   * @return True if the entry existed and was updated.
   */
  bool setReactionPendingRecipients( VNumber reactor_id, const VNumberSet& pending_recipient_ids );

  /** @brief Returns reactor_id's own reaction, or a default-constructed (isValid() == false) one if they haven't reacted. */
  [[nodiscard]] ChatMessageReaction reaction( VNumber reactor_id ) const;

  /** @brief Returns every reaction on this message, keyed by reactor. */
  [[nodiscard]] inline const QHash<VNumber, ChatMessageReaction>& reactions() const noexcept;

  /** @brief Checks whether anyone has reacted to this message. */
  [[nodiscard]] inline bool hasReactions() const noexcept;

  /**
   * @brief Returns who still has to be told that the local user removed their own reaction -- the removal-side twin of ChatMessageReaction::pendingRecipientIds.
   *
   * **Deliberately not a tombstone entry in reactions()**: a removed
   * reaction is erased outright (every reader of reactions() can then
   * trust each entry to be a real, visible reaction), so the sender-side
   * "removal not yet delivered to everyone" bookkeeping needs its own
   * home. Persisted with the message, drained by Core exactly like the
   * set-side pending set, empty in every other case.
   */
  [[nodiscard]] inline const VNumberSet& pendingReactionRemovalRecipientIds() const noexcept;

  /** @brief Sets who still has to be told about the local user's own reaction removal -- see pendingReactionRemovalRecipientIds(). */
  inline void setPendingReactionRemovalRecipientIds( const VNumberSet& pending_recipient_ids );

  /**
   * @brief Copies every reaction-related field (reactions() and pendingReactionRemovalRecipientIds()) from other, leaving everything else untouched.
   *
   * Core keeps more than one resident copy of a message it is still
   * tracking (delivery acks, pending reaction sends) and re-persists
   * whichever copy it just mutated -- this is how a reaction applied to
   * one copy reaches the others before their next save, so no copy ever
   * writes a reaction-free payload over a reaction-carrying one.
   * @param other The copy whose reaction state is authoritative.
   */
  void copyReactionStateFrom( const ChatMessage& other );

  // Recipient Management

  /**
   * @brief Adds a recipient VNumber to the receipt tracking map.
   * @param recipientId VNumber of the target recipient.
   * @return True if inserted successfully; false if invalid or duplicate.
   */
  bool addRecipient( VNumber recipientId );

  /**
   * @brief Adds a collection of recipients to the receipt tracking map.
   * @param recipients VNumberSet of target recipients.
   * @return Number of newly added recipients.
   */
  int addRecipients( const VNumberSet& recipients );

  /**
   * @brief Removes a recipient from the receipt tracking map: the message is no longer owed to it.
   *
   * **Removed, not marked Failed**: a group copy whose recipient went
   * out of sight, or an invitation that expired before its invitee came
   * back, is simply not owed any more -- the message was never meant to
   * reach it. A copy of the room of whoever is online now that missed its
   * deadline is the other case: it was meant to, did not, and stays as a
   * `Failed` recipient ("not delivered").
   * @param recipientId VNumber of the recipient to forget.
   * @return True if it was a recipient.
   */
  bool removeRecipient( VNumber recipientId );

  /**
   * @brief Updates the receipt state and timestamps for a specific recipient.
   *
   * **Never undoes a confirmation**: once a recipient is Delivered it never
   * goes back to Pending, Sent or Failed, and once Read never back to
   * Delivered either, and a repeated confirmation keeps the first timestamp.
   * The same receipt can arrive twice (a DeliveryAck resent over another
   * connection, a late one after the ReadAck); below Delivered the state
   * still moves freely, since a resend puts a Sent recipient back to Pending.
   * @param recipientId VNumber of the target recipient.
   * @param state New ReceiptState value.
   * @param dt Timestamp associated with state change.
   */
  void updateRecipientState( VNumber recipientId, ReceiptState state, const QDateTime& dt = QDateTime::currentDateTimeUtc() );

  /**
   * @brief Puts a recipient's receipt back exactly as stored -- state and both timestamps -- adding the recipient if absent.
   *
   * **Only for reading a message back from the database**, which is the
   * truth: unlike updateRecipientState() it never judges a transition.
   * @param info The stored receipt; ignored when its recipientId is ID_INVALID.
   */
  void restoreRecipientInfo( const RecipientInfo& info );

  /**
   * @brief Retrieves the receipt state for a specific recipient.
   * @param recipientId VNumber of the recipient to query.
   * @return Current ReceiptState.
   */
  [[nodiscard]] ReceiptState recipientState( VNumber recipientId ) const;

  /**
   * @brief Returns all registered recipient VNumbers.
   * @return VNumberSet containing all recipient IDs.
   */
  [[nodiscard]] VNumberSet recipients() const;

  /**
   * @brief Returns recipient VNumbers that are pending delivery or failed.
   * @return VNumberSet of pending or failed recipient IDs.
   */
  [[nodiscard]] VNumberSet pendingRecipients() const;

  /**
   * @brief Returns true once every recipient has reached ReceiptState::Delivered or ReceiptState::Read.
   *
   * Deliberately distinct from pendingRecipients().isEmpty(): that query is
   * scoped to Pending/Failed alone (kept that way for a future retry
   * mechanism, see its own comment), so it already reports "empty" the
   * moment every recipient is merely Sent -- too early for a caller that
   * specifically needs "has every recipient actually acknowledged this",
   * e.g. Core::onChatMessageReceiptReceived() deciding when it can safely
   * stop tracking a message's outstanding delivery acks.
   * @return True if no recipient is still Pending, Sent, or Failed.
   */
  [[nodiscard]] bool allRecipientsDelivered() const;

  /**
   * @brief Returns true once every recipient has reached ReceiptState::Read.
   *
   * Mirrors allRecipientsDelivered() exactly, one state stricter -- see that
   * method's own doc comment for the same reasoning (pendingRecipients()
   * alone is too early). Used by Core::onChatMessageReceiptReceived()/
   * onChatMessageReadReceived() to decide when an entry can finally leave
   * Core::m_pendingDeliveryAcks, since Read (not just Delivered) is a
   * reachable state for the sender's own bookkeeping.
   * @return True if no recipient is still Pending, Sent, Delivered, or Failed.
   */
  [[nodiscard]] bool allRecipientsRead() const;

  /**
   * @brief Returns detailed receipt information for a recipient.
   * @param recipientId VNumber of the recipient to query.
   * @return RecipientInfo structure.
   */
  [[nodiscard]] RecipientInfo recipientInfo( VNumber recipientId ) const;

  // Aggregated State Helpers for GUI

  /**
   * @brief Computes the overall aggregated status across all recipients.
   *
   * **A Failed recipient does not fail the message**: it is left out, and
   * the message is Failed only when every recipient is -- a message of
   * the room of whoever is online now that reached nine people out of
   * ten is Delivered, the tenth "not delivered" in its Info screen.
   * @return Aggregated ReceiptState for UI rendering.
   */
  [[nodiscard]] ReceiptState overallState() const;

  /**
   * @brief Counts the number of recipients who have read the message.
   * @return Total count of read receipts.
   */
  [[nodiscard]] int readCount() const;

  /**
   * @brief Returns total number of registered recipients.
   * @return Total count of recipients.
   */
  [[nodiscard]] inline int totalRecipients() const noexcept;

  // JSON Serialization

  /**
   * @brief Serializes what the database keeps encrypted of this message: its content, never its state.
   *
   * The text, the auto-response flag, the attachment, the reply and
   * forward snapshots, the four invitations, the poll with its votes and the text's kind --
   * what is opened only to show the message or to send it. **Deliberately not the identifiers,
   * the time, the sender, the receipts, the reactions, the star or the
   * voice-played flag**: the database keeps those in columns and rows of
   * their own, so that counting, marking read or applying a receipt never
   * decrypts a message. The wire never uses this JSON (ChatMessagePayload
   * is its own QDataStream).
   * @return The content fields as a JSON object.
   */
  [[nodiscard]] QJsonObject toJsonObject() const;

  /**
   * @brief Reads back the content fields toJsonObject() writes, leaving every other field as it is.
   * @param json An object written by toJsonObject().
   */
  void fromJsonObject( const QJsonObject& json );

private:
  VNumber m_id{ ID_INVALID };
  QUuid m_messageUuid;
  VNumber m_groupId{ ID_INVALID };
  VNumber m_senderId{ ID_INVALID };

  QString m_text;
  QDateTime m_timestamp;
  bool m_isAutoResponse = false;
  bool m_isImportant = false;
  bool m_isVoicePlayed = false;
  std::optional<qint64> m_callLengthMsecs;
  bool m_isTemporary = false;
  bool m_isPersistent = true;
  bool m_isSystemLine = false;
  ChatMessageAttachment m_attachment;

  QUuid m_replyToMessageUuid;
  VNumber m_replyToSenderId{ ID_INVALID };
  QUuid m_replyToSenderUuid;
  QString m_replyToTextExcerpt;
  ChatMessageAttachment m_replyToAttachment;

  VNumber m_forwardedFromSenderId{ ID_INVALID };
  QString m_forwardedFromSenderName;
  QUuid m_forwardedFromSenderUuid;
  GroupInvitation m_invitation;
  GroupInvitationAnswer m_invitationAnswer;
  PluginInvitation m_pluginInvitation;
  PluginInvitationAnswer m_pluginInvitationAnswer;
  PluginMissedAttempt m_pluginMissedAttempt;
  ChatPoll m_poll;
  ChatTextFormat m_textFormat;
  QByteArray m_newerWire;
  DefaultChatPreview m_defaultChatPreview;
  bool m_sentToEveryone = false;
  bool m_wasPhotoOrVideo = false;
  std::optional<quint32> m_compactId;
  bool m_overMesh = false;
  ChatMessagePublicSender m_publicSender;
  bool m_callForHelp = false;
  bool m_arrivesQuietly = false;
  QList<ChatMention> m_mentions;
  bool m_mentionsMe = false;

  QDateTime m_editedAt;
  QDateTime m_changeShownAt;
  QDateTime m_deletedAt;
  bool m_isReplyToDeleted = false;
  VNumberSet m_pendingChangeRecipientIds;

  QHash<VNumber, ChatMessageReaction> m_reactions;
  VNumberSet m_pendingReactionRemovalRecipientIds;

  QHash<VNumber, RecipientInfo> m_receipts;
};

// Inline Functions
inline bool ChatMessage::operator==( const ChatMessage& other ) const noexcept { return !m_messageUuid.isNull() && m_messageUuid == other.m_messageUuid; }
inline bool ChatMessage::operator!=( const ChatMessage& other ) const noexcept { return !( *this == other ); }
inline bool ChatMessage::isValid() const noexcept { return !m_messageUuid.isNull(); }
inline VNumber ChatMessage::id() const noexcept { return m_id; }
inline void ChatMessage::setId( VNumber id ) noexcept { m_id = id; }
inline const QUuid& ChatMessage::messageUuid() const noexcept { return m_messageUuid; }
inline void ChatMessage::setMessageUuid( const QUuid& id ) noexcept { m_messageUuid = id; }
inline VNumber ChatMessage::groupId() const noexcept { return m_groupId; }
inline void ChatMessage::setGroupId( VNumber id ) noexcept { m_groupId = id; }
inline VNumber ChatMessage::senderId() const noexcept { return m_senderId; }
inline void ChatMessage::setSenderId( VNumber id ) noexcept { m_senderId = id; }
inline const QString& ChatMessage::text() const noexcept { return m_text; }
inline void ChatMessage::setText( const QString& text ) { m_text = text; }
inline const QDateTime& ChatMessage::timestamp() const noexcept { return m_timestamp; }
inline void ChatMessage::setTimestamp( const QDateTime& dt ) { m_timestamp = dt; }
inline bool ChatMessage::isAutoResponse() const noexcept { return m_isAutoResponse; }
inline void ChatMessage::setAutoResponse( bool is_auto_response ) noexcept { m_isAutoResponse = is_auto_response; }
inline bool ChatMessage::isImportant() const noexcept { return m_isImportant; }
inline void ChatMessage::setImportant( bool is_important ) noexcept { m_isImportant = is_important; }
inline bool ChatMessage::isVoicePlayed() const noexcept { return m_isVoicePlayed; }
inline void ChatMessage::setVoicePlayed( bool is_voice_played ) noexcept { m_isVoicePlayed = is_voice_played; }
inline std::optional<qint64> ChatMessage::callLengthMsecs() const noexcept { return m_callLengthMsecs; }
inline void ChatMessage::setCallLengthMsecs( std::optional<qint64> msecs ) noexcept { m_callLengthMsecs = msecs; }
inline bool ChatMessage::isTemporary() const noexcept { return m_isTemporary; }
inline void ChatMessage::setTemporary( bool is_temporary ) noexcept { m_isTemporary = is_temporary; }
inline bool ChatMessage::isPersistent() const noexcept { return m_isPersistent; }
inline void ChatMessage::setPersistent( bool is_persistent ) noexcept { m_isPersistent = is_persistent; }
inline bool ChatMessage::isSystemLine() const noexcept { return m_isSystemLine; }
inline void ChatMessage::setSystemLine( bool is_system_line ) noexcept { m_isSystemLine = is_system_line; }
inline const ChatMessageAttachment& ChatMessage::attachment() const noexcept { return m_attachment; }
inline void ChatMessage::setAttachment( const ChatMessageAttachment& attachment ) { m_attachment = attachment; }
inline bool ChatMessage::hasAttachment() const noexcept { return !m_attachment.fileName.isEmpty(); }
inline const QUuid& ChatMessage::replyToMessageUuid() const noexcept { return m_replyToMessageUuid; }
inline void ChatMessage::setReplyToMessageUuid( const QUuid& message_uuid ) noexcept { m_replyToMessageUuid = message_uuid; }
inline VNumber ChatMessage::replyToSenderId() const noexcept { return m_replyToSenderId; }
inline void ChatMessage::setReplyToSenderId( VNumber sender_id ) noexcept { m_replyToSenderId = sender_id; }
inline const QUuid& ChatMessage::replyToSenderUuid() const noexcept { return m_replyToSenderUuid; }
inline void ChatMessage::setReplyToSenderUuid( const QUuid& sender_uuid ) noexcept { m_replyToSenderUuid = sender_uuid; }
inline const QString& ChatMessage::replyToTextExcerpt() const noexcept { return m_replyToTextExcerpt; }
inline void ChatMessage::setReplyToTextExcerpt( const QString& text_excerpt ) { m_replyToTextExcerpt = text_excerpt; }
inline const ChatMessageAttachment& ChatMessage::replyToAttachment() const noexcept { return m_replyToAttachment; }
inline void ChatMessage::setReplyToAttachment( const ChatMessageAttachment& attachment ) { m_replyToAttachment = attachment; }
inline bool ChatMessage::isReply() const noexcept { return !m_replyToMessageUuid.isNull(); }
inline VNumber ChatMessage::forwardedFromSenderId() const noexcept { return m_forwardedFromSenderId; }
inline void ChatMessage::setForwardedFromSenderId( VNumber sender_id ) noexcept { m_forwardedFromSenderId = sender_id; }
inline const QString& ChatMessage::forwardedFromSenderName() const noexcept { return m_forwardedFromSenderName; }
inline void ChatMessage::setForwardedFromSenderName( const QString& sender_name ) { m_forwardedFromSenderName = sender_name; }
inline const QUuid& ChatMessage::forwardedFromSenderUuid() const noexcept { return m_forwardedFromSenderUuid; }
inline void ChatMessage::setForwardedFromSenderUuid( const QUuid& sender_uuid ) noexcept { m_forwardedFromSenderUuid = sender_uuid; }
inline bool ChatMessage::isForwarded() const noexcept { return m_forwardedFromSenderId != ID_INVALID || !m_forwardedFromSenderUuid.isNull(); }
inline const GroupInvitation& ChatMessage::invitation() const noexcept { return m_invitation; }
inline void ChatMessage::setInvitation( const GroupInvitation& invitation ) { m_invitation = invitation; }
inline bool ChatMessage::isInvitation() const noexcept { return m_invitation.isValid(); }
inline const GroupInvitationAnswer& ChatMessage::invitationAnswer() const noexcept { return m_invitationAnswer; }
inline void ChatMessage::setInvitationAnswer( const GroupInvitationAnswer& answer ) { m_invitationAnswer = answer; }
inline bool ChatMessage::isInvitationAnswer() const noexcept { return m_invitationAnswer.isValid(); }
inline const PluginInvitation& ChatMessage::pluginInvitation() const noexcept { return m_pluginInvitation; }
inline void ChatMessage::setPluginInvitation( const PluginInvitation& invitation ) { m_pluginInvitation = invitation; }
inline bool ChatMessage::isPluginInvitation() const noexcept { return m_pluginInvitation.isValid(); }
inline const PluginInvitationAnswer& ChatMessage::pluginInvitationAnswer() const noexcept { return m_pluginInvitationAnswer; }
inline void ChatMessage::setPluginInvitationAnswer( const PluginInvitationAnswer& answer ) { m_pluginInvitationAnswer = answer; }
inline bool ChatMessage::isPluginInvitationAnswer() const noexcept { return m_pluginInvitationAnswer.isValid(); }
inline const PluginMissedAttempt& ChatMessage::pluginMissedAttempt() const noexcept { return m_pluginMissedAttempt; }
inline void ChatMessage::setPluginMissedAttempt( const PluginMissedAttempt& attempt ) { m_pluginMissedAttempt = attempt; }
inline bool ChatMessage::isPluginMissedAttempt() const noexcept { return m_pluginMissedAttempt.isValid(); }
inline bool ChatMessage::isWrittenHere() const noexcept { return ( m_pluginMissedAttempt.isValid() && m_pluginMissedAttempt.writtenHere ) || m_defaultChatPreview.isValid(); }
inline const ChatPoll& ChatMessage::poll() const noexcept { return m_poll; }
inline void ChatMessage::setPoll( const ChatPoll& poll ) { m_poll = poll; }
inline bool ChatMessage::isPoll() const noexcept { return m_poll.isValid(); }
inline const ChatTextFormat& ChatMessage::textFormat() const noexcept { return m_textFormat; }
inline void ChatMessage::setTextFormat( const ChatTextFormat& text_format ) { m_textFormat = text_format; }
inline const QByteArray& ChatMessage::newerWire() const noexcept { return m_newerWire; }
inline void ChatMessage::setNewerWire( const QByteArray& newer_wire ) { m_newerWire = newer_wire; }
inline bool ChatMessage::isCode() const noexcept { return m_textFormat.isCode(); }
inline const DefaultChatPreview& ChatMessage::defaultChatPreview() const noexcept { return m_defaultChatPreview; }
inline void ChatMessage::setDefaultChatPreview( const DefaultChatPreview& preview ) { m_defaultChatPreview = preview; }
inline bool ChatMessage::isDefaultChatPreview() const noexcept { return m_defaultChatPreview.isValid(); }
inline bool ChatMessage::isSentToEveryone() const noexcept { return m_sentToEveryone; }
inline void ChatMessage::setSentToEveryone( bool sent_to_everyone ) noexcept { m_sentToEveryone = sent_to_everyone; }
inline const std::optional<quint32>& ChatMessage::compactId() const noexcept { return m_compactId; }
inline void ChatMessage::setCompactId( quint32 compact_id ) noexcept { m_compactId = compact_id; }
inline bool ChatMessage::isOverMesh() const noexcept { return m_overMesh; }
inline void ChatMessage::setOverMesh( bool over_mesh ) noexcept { m_overMesh = over_mesh; }
inline const ChatMessagePublicSender& ChatMessage::publicSender() const noexcept { return m_publicSender; }
inline void ChatMessage::setPublicSender( const ChatMessagePublicSender& sender ) { m_publicSender = sender; }
inline bool ChatMessage::hasPublicSender() const noexcept { return m_publicSender.isValid(); }
inline bool ChatMessage::isCallForHelp() const noexcept { return m_callForHelp; }
inline void ChatMessage::setCallForHelp( bool call_for_help ) noexcept { m_callForHelp = call_for_help; }
inline bool ChatMessage::arrivesQuietly() const noexcept { return m_arrivesQuietly; }
inline void ChatMessage::setArrivesQuietly( bool arrives_quietly ) noexcept { m_arrivesQuietly = arrives_quietly; }
inline const QList<ChatMention>& ChatMessage::mentions() const noexcept { return m_mentions; }
inline void ChatMessage::setMentions( const QList<ChatMention>& mentions ) { m_mentions = mentions; }
inline bool ChatMessage::mentionsMe() const noexcept { return m_mentionsMe; }
inline void ChatMessage::setMentionsMe( bool mentions_me ) noexcept { m_mentionsMe = mentions_me; }
inline const QDateTime& ChatMessage::editedAt() const noexcept { return m_editedAt; }
inline void ChatMessage::setEditedAt( const QDateTime& edited_at ) { m_editedAt = edited_at; }
inline bool ChatMessage::isEdited() const noexcept { return m_editedAt.isValid() && !m_deletedAt.isValid(); }
inline const QDateTime& ChatMessage::changeShownAt() const noexcept { return m_changeShownAt; }
inline void ChatMessage::setChangeShownAt( const QDateTime& change_shown_at ) { m_changeShownAt = change_shown_at; }
inline const QDateTime& ChatMessage::deletedAt() const noexcept { return m_deletedAt; }
inline void ChatMessage::setDeletedAt( const QDateTime& deleted_at ) { m_deletedAt = deleted_at; }
inline bool ChatMessage::isDeleted() const noexcept { return m_deletedAt.isValid(); }
inline bool ChatMessage::wasPhotoOrVideo() const noexcept { return m_wasPhotoOrVideo; }
inline bool ChatMessage::isReplyToDeleted() const noexcept { return m_isReplyToDeleted; }
inline const VNumberSet& ChatMessage::pendingChangeRecipientIds() const noexcept { return m_pendingChangeRecipientIds; }
inline void ChatMessage::setPendingChangeRecipientIds( const VNumberSet& recipient_ids ) { m_pendingChangeRecipientIds = recipient_ids; }
inline const QHash<VNumber, ChatMessageReaction>& ChatMessage::reactions() const noexcept { return m_reactions; }
inline bool ChatMessage::hasReactions() const noexcept { return !m_reactions.isEmpty(); }
inline const VNumberSet& ChatMessage::pendingReactionRemovalRecipientIds() const noexcept { return m_pendingReactionRemovalRecipientIds; }
inline void ChatMessage::setPendingReactionRemovalRecipientIds( const VNumberSet& pending_recipient_ids ) { m_pendingReactionRemovalRecipientIds = pending_recipient_ids; }
inline int ChatMessage::totalRecipients() const noexcept { return m_receipts.size(); }

using ReceiptState = ChatMessage::ReceiptState;
using RecipientInfo = ChatMessage::RecipientInfo;

Q_DECLARE_METATYPE( ChatMessage )
Q_DECLARE_METATYPE( ChatMessage::ReceiptState )

#endif // MM_CHAT_MESSAGE_H
