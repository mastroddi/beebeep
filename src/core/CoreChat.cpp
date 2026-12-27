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

/**
 * @file CoreChat.cpp
 * @brief Core member implementations for ChatMessage send/receive, delivery
 * and read receipts, history requests, and the resident unread-count/
 * read-cursor caches.
 *
 * Split out of Core.cpp, which had grown too large, purely by topic -- same
 * single Core class, same Core.h, no behavior change. See
 * CoreUser.cpp/CoreGroup.cpp/CoreConnection.cpp for the other three slices.
 */

#include "Core.h"
#include "CoreChatFactsSource.h"
#include "ChatHistorySearch.h"
#include "ChatArchiveRules.h"
#include "ChatMentionScanner.h"
#include "ChatMessagePayload.h"
#include "ChatMessageReactionPayload.h"
#include "ChatMessageReadPayload.h"
#include "ChatMessageReadRequestPayload.h"
#include "ChatMessageReceiptPayload.h"
#include "ThreadHandOff.h"
#include "DefaultChatName.h"
#include "LastWriterStamp.h"
#include "Log.h"
#include "LogText.h"
#include "MutedChatStore.h"
#include "ArchivedChatStore.h"
#include "PinnedMessageStore.h"
#include "PluginHost.h"
#include "RemoteFileName.h"
#include "SmartDefaultChatPlacement.h"
#include "SmartWaitingReason.h"
#include "TextRules.h"
#include "TypingIndicatorPayload.h"

#include <QDateTime>
#include <QDebug>
#include <QSet>

#include <algorithm>
#include <utility>

namespace
{

/**
 * How many onTickEvent() ticks a ChatMessage may sit ReceiptState::Sent,
 * unacknowledged, before retryUnacknowledgedChatMessages() re-enqueues it to
 * a recipient who is currently reachable, directly or through a relay hop -- roughly 30 seconds at
 * TickManager's default ~1s interval, same "ticks, not wall-clock time"
 * reasoning as c_inactiveUserCheckIntervalTicks (Core.cpp). Generous on
 * purpose: comfortably above ordinary network round-trip time so a
 * merely-slow ack never triggers a needless duplicate send, short enough
 * that a genuinely lost DeliveryAck is retried within a timeframe the
 * sender would still call "quick".
 */
constexpr int c_chatMessageAckRetryIntervalTicks = 30;


/**
 * How many onTickEvent() ticks a sender's m_pendingReadAcks entry may sit with
 * no further onMessageMarkedRead() activity before flushPendingReadAcks()
 * sends it -- roughly 1-2 seconds at TickManager's default ~1s interval, the
 * "user stopped scrolling" window. Short on purpose, unlike
 * c_chatMessageAckRetryIntervalTicks above: this is a debounce for a fast
 * local event burst, not a network retry grace period.
 */
constexpr int c_readAckFlushDelayTicks = 2;

/**
 * Most transfers onChatMessagesRemoved() cancels for one message: one per
 * recipient of a file sent to a group, bounded so a transfer that will not
 * end on a cancel cannot keep the loop going.
 */
constexpr int c_maxTransferCancelsPerMessage = 256;

} // anonymous namespace

QDateTime Core::receiptArrivalTime( const ChatMessage& chat_message ) const
{
  const QDateTime now = m_clockGuard.nowUtc();
  const QDateTime written = chat_message.timestamp();
  return ( written.isValid() && now < written ) ? written : now;
}

void Core::loadUnreadCounts( const UnreadCounts& counts )
{
  m_unreadCounts = counts.messages;
  m_unreadMentionCounts = counts.mentions;
  m_unreadCountsAtLoad = counts.messages;
  m_unreadMentionCountsAtLoad = counts.mentions;

  qCDebug( lcCore ) << qPrintable( objectName() ) << "loaded unread counts for" << counts.messages.size() << "chat(s) from the database," << counts.mentions.size() << "with mentions";
}

void Core::loadWrittenHereMessageUuids( const QSet<QUuid>& message_uuids )
{
  m_writtenHereMessageUuids = message_uuids;
}

bool Core::isWrittenHereMessage( const QUuid& message_uuid ) const
{
  return m_writtenHereMessageUuids.contains( message_uuid );
}

void Core::loadChatIdsWithMessages( const QSet<VNumber>& chat_ids )
{
  m_chatIdsWithMessages = chat_ids;

  qCDebug( lcCore ) << qPrintable( objectName() ) << "loaded" << chat_ids.size() << "chat(s) with at least one message from the database";
}

void Core::loadLastReactions( const QHash<VNumber, ChatLastReaction>& last_reactions )
{
  m_lastReactionByChatId = last_reactions;

  qCDebug( lcCore ) << qPrintable( objectName() ) << "loaded the last reaction of" << last_reactions.size() << "chat(s) from the database";
}

void Core::loadLastMessages( const QHash<VNumber, ChatMessage>& last_messages )
{
  m_lastMessageByChatId = last_messages;

  // The newest message of each chat is the floor of whatever arrives next,
  // and the newest of them all is half of ClockGuard's own stored floor:
  // this installation cannot plausibly be running before the last thing it
  // already wrote down.
  for( const ChatMessage& last_message : last_messages )
  {
    m_chatMessagePlacement.noteMessage( last_message.groupId(), last_message.timestamp() );
    m_clockGuard.raiseStoredFloorFromMessage( last_message.timestamp() );
  }
  m_clockGuard.start(); // re-evaluated: the floor just moved
  emitClockStateIfChanged();

  qCDebug( lcCore ) << qPrintable( objectName() ) << "loaded the most recent message for" << last_messages.size() << "chat(s) from the database";
}

void Core::loadUndeliveredOutgoingChatMessages( const QList<ChatMessage>& messages )
{
  int requeued_messages = 0;

  int requeued_reactions = 0;
  int requeued_changes = 0;
  int requeued_votes = 0;

  for( ChatMessage chat_message : messages ) // by value, recipient states reset below
  {
    requeued_reactions += requeuePendingReaction( chat_message ) ? 1 : 0;
    requeued_changes += requeuePendingChange( chat_message ) ? 1 : 0;
    requeued_votes += requeuePendingVote( chat_message ) ? 1 : 0;

    if( chat_message.senderId() != ID_LOCAL_USER || m_pendingDeliveryAcks.contains( chat_message.messageUuid() ) )
      continue;

    // **The room never queues**: a message to whoever was online when it
    // was written is never posted again at start. One the previous run
    // closed within its deadline still owes copies; they are "not
    // delivered" now, and the row is corrected once so the next start
    // finds nothing to look at.
    if( chat_message.groupId() == ID_DEFAULT_CHAT )
    {
      VNumberSet failed_recipients;
      for( VNumber recipient_id : chat_message.recipients() )
      {
        const ReceiptState state = chat_message.recipientState( recipient_id );
        if( recipient_id != ID_LOCAL_USER && ( state == ReceiptState::Pending || state == ReceiptState::Sent ) )
        {
          chat_message.updateRecipientState( recipient_id, ReceiptState::Failed );
          failed_recipients.add( recipient_id );
        }
      }
      if( !failed_recipients.isEmpty() )
      {
        m_networkStats.noteDefaultChatCopiesFailed( static_cast<int>( failed_recipients.size() ) );
        // Each copy's row written once, Failed: the next start finds
        // nothing to look at. At startup no model holds the message yet.
        for( VNumber recipient_id : failed_recipients )
          announceReceipt( chat_message, recipient_id, ChatMessageReceiptReason::NotDeliveredInTime );
      }
      continue;
    }

    const Message wire_message( Message::Type::ChatMessage, outgoingChatMessagePayload( chat_message ).toByteArray() );
    bool requeued = false;

    for( VNumber recipient_id : chat_message.recipients() )
    {
      const ReceiptState state = chat_message.recipientState( recipient_id );
      if( recipient_id == ID_LOCAL_USER || ( state != ReceiptState::Pending && state != ReceiptState::Sent ) )
        continue;

      if( !m_userManager.findUser( recipient_id ).isValid() )
        continue; // removed since -- the drain could never reach this id, it would sit in the outbox forever

      // Resident copy only -- see this method's own doc comment. A copy
      // that had left may be stored on the other side: remembered, so an
      // edit or a deletion holds for its acknowledgment (SmartMessageChange).
      if( state == ReceiptState::Sent )
        m_copiesLeftBeforeStart[ chat_message.messageUuid() ].add( recipient_id );
      chat_message.updateRecipientState( recipient_id, ReceiptState::Pending );
      post( recipient_id, wire_message, SmartOutbox::Kind::Backlog );
      requeued = true;
    }

    if( requeued )
    {
      m_pendingDeliveryAcks.insert( chat_message.messageUuid(), chat_message );
      ++requeued_messages;
    }
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "re-queued" << requeued_messages << "undelivered outgoing chat message(s)," << requeued_reactions << "pending reaction(s),"
                     << requeued_changes << "pending change(s) and" << requeued_votes << "pending vote(s) from the database";
  refreshWaitingMessages();
}

bool Core::requeuePendingReaction( const ChatMessage& chat_message )
{
  const QUuid message_uuid = chat_message.messageUuid();
  if( m_pendingReactionDeliveries.contains( message_uuid ) )
    return false;

  const ChatMessageReaction own_reaction = chat_message.reaction( ID_LOCAL_USER );
  const VNumberSet pending_set = own_reaction.isValid() ? own_reaction.pendingRecipientIds : VNumberSet();
  const VNumberSet pending_removal = chat_message.pendingReactionRemovalRecipientIds();
  if( pending_set.isEmpty() && pending_removal.isEmpty() )
    return false;

  const QUuid group_uuid = resolveOutgoingChatUuid( chat_message.groupId() );
  ChatMessage tracked_copy = chat_message;
  bool requeued = false;

  // A recipient this installation no longer knows can never be reached
  // (the drain would never pick it up) -- pruned from the tracked copy's
  // own pending sets rather than left there forever, so the sets can still
  // drain to empty and the entry be forgotten. Same "removed since"
  // reasoning as the chat message half of loadUndeliveredOutgoingChatMessages().
  if( !pending_set.isEmpty() )
  {
    VNumberSet reachable_set;
    const Message wire_message( Message::Type::ChatMessageReaction, ChatMessageReactionPayload( message_uuid, group_uuid, own_reaction.emoji, own_reaction.timestamp ).toByteArray() );
    for( VNumber recipient_id : pending_set )
    {
      if( !m_userManager.findUser( recipient_id ).isValid() )
        continue;

      post( recipient_id, wire_message, SmartOutbox::Kind::Backlog );
      reachable_set.add( recipient_id );
      requeued = true;
    }
    tracked_copy.setReactionPendingRecipients( ID_LOCAL_USER, reachable_set );
  }

  if( !pending_removal.isEmpty() )
  {
    // A fresh timestamp: any removal is newer than the set it cancels, and
    // the original removal instant was never worth persisting on its own.
    VNumberSet reachable_removal;
    const Message wire_message( Message::Type::ChatMessageReaction,
      ChatMessageReactionPayload( message_uuid, group_uuid, QString(), LastWriterStamp::next( m_clockGuard.nowUtc(), own_reaction.timestamp ) ).toByteArray() );
    for( VNumber recipient_id : pending_removal )
    {
      if( !m_userManager.findUser( recipient_id ).isValid() )
        continue;

      post( recipient_id, wire_message, SmartOutbox::Kind::Backlog );
      reachable_removal.add( recipient_id );
      requeued = true;
    }
    tracked_copy.setPendingReactionRemovalRecipientIds( reachable_removal );
  }

  if( requeued )
    m_pendingReactionDeliveries.insert( message_uuid, tracked_copy );

  return requeued;
}

bool Core::resolveChatParticipants( VNumber chat_id, QUuid* out_group_uuid, VNumberSet* out_recipients )
{
  QUuid group_uuid; // stays null for a private 1-to-1 chat
  VNumberSet recipients;

  if( chat_id == ID_DEFAULT_CHAT )
  {
    // **The room of whoever is online now, Contacts or not**: the default
    // group's members -- participating, online over a direct link or
    // reported reachable through a relay (applyDefaultGroupMembership());
    // a peer leaves it with its last path (so a peer arriving later never
    // gets what was written before). The room is
    // public: a stranger on the same Wi-Fi is in it as a Contact is. Out
    // of sight of our circles a peer is never online, so never a member;
    // asked anyway for the moment between our Bye and its link going down.
    group_uuid = m_groupManager.defaultGroup().privateUuid();
    for( VNumber member_id : m_groupManager.defaultGroup().usersId() )
    {
      if( member_id != ID_LOCAL_USER && !isUserKnownOutOfSight( member_id ) )
        recipients.add( member_id );
    }
  }
  else
  {
    const Group group = m_groupManager.findGroup( chat_id );
    if( group.isValid() && group.groupType() == Group::CustomGroup )
    {
      // **A member out of sight is no recipient**: a group can hold two
      // people who do not see each other, and each receives the group
      // only from the members in its sight -- so nothing is queued for
      // one we know out of ours (isKnownOutOfSight(): fresh values only;
      // a copy queued meanwhile is withdrawn once they say so,
      // withdrawGroupCopiesOutOfSight()).
      group_uuid = group.privateUuid();
      for( VNumber member_id : group.usersId() )
      {
        if( isLegacyMemberInDoubt( group, member_id ) )
          qCDebug( lcCore ) << qPrintable( objectName() ) << "nothing of group id" << chat_id << "to user id" << member_id
                             << "-- several 5.x people have that account, and the group is not ours alone: nobody can say which one is its member";
        else if( !isUserKnownOutOfSight( member_id ) )
          recipients.add( member_id );
      }
    }
    else
    {
      const User peer = m_userManager.findUser( chat_id );
      if( !peer.isValid() )
        return false; // not the default chat, not a known CustomGroup, not a known peer -- nothing to send to

      m_groupManager.privateGroupForUser( chat_id ); // lazily materialize the PrivateGroup entry, first real caller
      recipients.add( chat_id );
    }
  }
  recipients.remove( ID_LOCAL_USER );

  *out_group_uuid = group_uuid;
  *out_recipients = recipients;
  return true;
}

bool Core::isDefaultChatHintMember( VNumber user_id ) const
{
  return m_groupManager.defaultGroup().hasUser( user_id ) && effectiveRelationship( user_id ) == User::Contact;
}

bool Core::admitDefaultChatSend( const QString& text )
{
  // First: the administrator's word, whatever the text.
  if( !m_beepSendAllowed )
  {
    m_lastDefaultChatRefusal = DefaultChatRefusal::ReceiveOnly;
    m_lastDefaultChatRefusalReason = QStringLiteral( "the administrator's beebeep.rc lets this computer only receive in %1" ).arg( DefaultChatName::englishTitle() );
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refusing to send to the room of whoever is online now -- [BEEP] Send=false";
    return false;
  }

  if( const int max_bytes = maxDefaultChatTextBytes(); TextRules::utf8Size( text ) > max_bytes )
  {
    m_lastDefaultChatRefusal = DefaultChatRefusal::TooLong;
    m_lastDefaultChatRefusalReason = QStringLiteral( "too long for %1: %2 bytes, at most %3" )
                                       .arg( DefaultChatName::englishTitle() ).arg( TextRules::utf8Size( text ) ).arg( max_bytes );
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refusing to send to the room of whoever is online now --" << TextRules::utf8Size( text )
                       << "bytes, at most" << max_bytes;
    return false;
  }

  // Nobody on the LAN, yet the beep may go over the mesh: the room is whoever is there, on the air too.
  refreshDefaultChatCap(); // the count of this very instant, not the last tick's
  if( defaultChatReach() == 0 && !m_meshBeep.wouldAdmit( meshBeepFacts(), m_monotonicClock.elapsed() ) )
  {
    m_lastDefaultChatRefusal = DefaultChatRefusal::NobodyOnline;
    m_lastDefaultChatRefusalReason = QStringLiteral( "nobody in %1 right now" ).arg( DefaultChatName::englishTitle() );
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refusing to send to the room of whoever is online now -- nobody there to receive it";
    return false;
  }

  if( !m_defaultChatCap.maySend() )
  {
    m_networkStats.noteDefaultChatSendRefused();
    m_lastDefaultChatRefusal = DefaultChatRefusal::TooManyPeople;
    m_lastDefaultChatRefusalReason = m_defaultChatCap.refusalReason();
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refusing to send to the room of whoever is online now --" << m_defaultChatCap.onlineUsersPeak()
                       << "people online at the recent peak, the cap is" << m_defaultChatConfig.maxOnlineUsers;
    return false;
  }

  // Last, so a message refused for another reason costs no token.
  if( !m_defaultChatPace.trySpend( ID_LOCAL_USER ) )
  {
    m_lastDefaultChatRefusal = DefaultChatRefusal::TooFast;
    m_lastDefaultChatRefusalReason = QStringLiteral( "too fast for %1: wait a moment before the next one" ).arg( DefaultChatName::englishTitle() );
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refusing to send to the room of whoever is online now -- over the pace of"
                       << m_defaultChatConfig.paceBurst << "every" << m_defaultChatConfig.paceIntervalMsecs << "ms";
    return false;
  }

  return true;
}

ChatMessage Core::sendChatMessage( VNumber chat_id, const QString& typed_text,
                                    const QUuid& reply_to_message_uuid, VNumber reply_to_sender_id, const QString& reply_to_text_excerpt,
                                    const ChatMessageAttachment& reply_to_attachment, const QDateTime& debug_timestamp_override,
                                    const QList<QUuid>& mention_hints )
{
  m_lastDefaultChatRefusal = DefaultChatRefusal::None;
  m_lastDefaultChatRefusalReason.clear();

  // Before anything reads it: the limit, the mentions and the wire all see what is sent.
  const QString text = TextRules::outgoingChatText( typed_text );
  if( text.isEmpty() )
    return ChatMessage();

  if( !TextRules::isChatTextWithinLimit( text ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing to send a chat message of" << text.size() << "characters -- over TextRules::c_maxChatTextLength";
    return ChatMessage();
  }

  if( chat_id == ID_LOCAL_USER )
    return ChatMessage(); // "messaging yourself" isn't a real chat -- see this method's own doc comment

  if( chat_id == ID_DEFAULT_CHAT && !m_userManager.localUser().preferences().participatesInDefaultChat() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refusing to send to the Default chat -- local participatesInDefaultChat is off";
    return ChatMessage();
  }

  if( chat_id == ID_DEFAULT_CHAT && !admitDefaultChatSend( text ) )
    return ChatMessage();

  QUuid group_uuid;
  VNumberSet recipients;
  if( !resolveChatParticipants( chat_id, &group_uuid, &recipients ) )
    return ChatMessage();

  ChatMessage message;
  stampOutgoingMessageUuid( message, group_uuid, recipients );
  message.setGroupId( chat_id );
  message.setSenderId( ID_LOCAL_USER );
  message.setText( text );
  if( debug_timestamp_override.isValid() )
  {
    message.setTimestamp( debug_timestamp_override ); // testing only, deliberately placed where the test says
    m_chatMessagePlacement.noteMessage( chat_id, debug_timestamp_override );
  }
  else
  {
    message.setTimestamp( m_chatMessagePlacement.placeWritten( chat_id, m_clockGuard.now() ) );
  }
  message.addRecipients( recipients );
  message.setMentions( scanMentions( chat_id, text, mention_hints ) );

  ChatMessagePayload payload( message.messageUuid(), text, group_uuid, message.timestamp() );
  payload.setMentions( message.mentions() );
  // A row written here in another's name is never quoted: the quotation would name it to its "sender". The text still goes.
  const bool quotes_written_here = isWrittenHereMessage( reply_to_message_uuid );
  if( quotes_written_here )
    qCWarning( lcCore ) << qPrintable( objectName() ) << "sends without its quotation: message" << qPrintable( reply_to_message_uuid.toString( QUuid::WithoutBraces ) ) << "was written here, never sent";
  if( !reply_to_message_uuid.isNull() && !quotes_written_here )
  {
    message.setReplyToMessageUuid( reply_to_message_uuid );
    message.setReplyToSenderId( reply_to_sender_id );
    message.setReplyToTextExcerpt( reply_to_text_excerpt );
    // Only the snapshot fields a quote shows -- see ChatMessage::replyToAttachment().
    ChatMessageAttachment quoted_attachment;
    quoted_attachment.fileName = reply_to_attachment.fileName;
    quoted_attachment.isVoiceMessage = reply_to_attachment.isVoiceMessage;
    quoted_attachment.durationMs = reply_to_attachment.durationMs;
    message.setReplyToAttachment( quoted_attachment );
    setPayloadReplyTo( payload, message );
  }

  return finishOutgoingChatMessage( message, payload, recipients );
}

void Core::setPayloadReplyTo( ChatMessagePayload& payload, const ChatMessage& chat_message ) const
{
  // **The room carries the quoted uuid alone**: its receivers build the
  // quotation from their own copy of the original, and one who arrived
  // after it shows "not available" -- a reply stays within the room's
  // bytes, and nobody is told what a person who was not there missed.
  if( chat_message.groupId() == ID_DEFAULT_CHAT )
  {
    payload.setReplyTo( chat_message.replyToMessageUuid(), QUuid(), QString(), ChatMessageAttachment() );
    return;
  }

  payload.setReplyTo( chat_message.replyToMessageUuid(), quotedSenderUuid( chat_message.replyToSenderId(), chat_message.replyToSenderUuid() ),
                      chat_message.replyToTextExcerpt(), chat_message.replyToAttachment() );
}

ChatMessage Core::forwardChatMessage( VNumber chat_id, const QString& text, VNumber forwarded_from_sender_id, const QString& forwarded_from_sender_name,
                                      const ChatTextFormat& text_format )
{
  if( text.trimmed().isEmpty() || !TextRules::isChatTextWithinLimit( text ) )
    return ChatMessage();

  if( chat_id == ID_LOCAL_USER )
    return ChatMessage(); // same rejection as sendChatMessage(), see its own doc comment

  if( chat_id == ID_DEFAULT_CHAT )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refusing to forward to the room of whoever is online now -- a message there is written, never forwarded";
    return ChatMessage();
  }

  QUuid group_uuid;
  VNumberSet recipients;
  if( !resolveChatParticipants( chat_id, &group_uuid, &recipients ) )
    return ChatMessage();

  ChatMessage message;
  stampOutgoingMessageUuid( message, group_uuid, recipients );
  message.setGroupId( chat_id );
  message.setSenderId( ID_LOCAL_USER );
  message.setText( text );
  message.setTimestamp( m_chatMessagePlacement.placeWritten( chat_id, m_clockGuard.now() ) );
  message.addRecipients( recipients );
  message.setForwardedFromSenderId( forwarded_from_sender_id );
  message.setForwardedFromSenderName( forwarded_from_sender_name );
  message.setTextFormat( text_format );

  ChatMessagePayload payload( message.messageUuid(), text, group_uuid, message.timestamp() );
  payload.setForwardedFrom( m_userManager.findUser( forwarded_from_sender_id ).privateUuid(), forwarded_from_sender_name );
  payload.setTextFormat( text_format );

  return finishOutgoingChatMessage( message, payload, recipients );
}

QList<ChatMessage> Core::forwardChatMessages( VNumber chat_id, const QList<ChatForwardItem>& items )
{
  // Reserved before the first leaves: each forwardChatMessage() then takes
  // a reserved id with no write of its own.
  QUuid group_uuid;
  VNumberSet recipients;
  if( chat_id != ID_DEFAULT_CHAT && chat_id != ID_LOCAL_USER && !items.isEmpty() && resolveChatParticipants( chat_id, &group_uuid, &recipients ) )
  {
    const User recipient = compactRecipientOf( group_uuid, recipients );
    if( recipient.isValid() )
      (void)reserveCompactMessageIds( { { recipient.privateUuid(), static_cast<int>( items.size() ) } } );
  }

  QList<ChatMessage> forwarded;
  forwarded.reserve( items.size() );
  for( const ChatForwardItem& item : items )
    forwarded.append( forwardChatMessage( chat_id, item.text, item.forwardedFromSenderId, item.forwardedFromSenderName, item.textFormat ) );
  return forwarded;
}

QList<ChatMessage> Core::sendChatMessageToUsers( const QList<VNumber>& user_ids, const QString& text )
{
  QList<VNumber> kept;
  QSet<VNumber> kept_ids; // a set beside the list: the list can be the whole user list
  QHash<QUuid, int> counts;
  for( const VNumber user_id : user_ids )
  {
    if( kept_ids.contains( user_id ) )
      continue;
    kept.append( user_id );
    kept_ids.insert( user_id );
    const User user = m_userManager.findUser( user_id );
    if( !user.isValid() || user.isLocal() )
      continue;
    VNumberSet recipient;
    recipient.add( user_id );
    if( compactRecipientOf( QUuid(), recipient ).isValid() )
      counts.insert( user.privateUuid(), 1 );
  }
  (void)reserveCompactMessageIds( counts ); // one write of every recipient's ceiling, one sync

  QList<ChatMessage> sent;
  sent.reserve( kept.size() );
  for( const VNumber user_id : std::as_const( kept ) )
  {
    const User user = m_userManager.findUser( user_id );
    sent.append( user.isValid() && !user.isLocal() ? sendChatMessage( user_id, text ) : ChatMessage() ); // a group's or the room's id is no user: refused
  }
  return sent;
}

void Core::setMessageStarred( VNumber chat_id, const QUuid& message_uuid, bool starred )
{
  if( message_uuid.isNull() )
    return;

  emit chatMessageStarredChanged( chat_id, message_uuid, starred );
}

void Core::markVoicePlayed( VNumber chat_id, const QUuid& message_uuid )
{
  if( message_uuid.isNull() )
    return;

  emit chatMessageVoicePlayed( chat_id, message_uuid );
}

void Core::writeCallLength( VNumber chat_id, const QUuid& message_uuid, qint64 msecs )
{
  if( message_uuid.isNull() || msecs < ChatMessage::c_callInterrupted )
    return;

  emit chatMessageCallLengthWritten( chat_id, message_uuid, msecs );
}

void Core::deleteMessageForMe( const QUuid& message_uuid )
{
  forgetMessageHere( message_uuid );
  emit messageDeleteRequested( message_uuid );
  refreshWaitingMessages();
}

void Core::forgetMessageHere( const QUuid& message_uuid )
{
  m_writtenHereMessageUuids.remove( message_uuid );

  // A chat-list preview must never keep naming a reaction on a message
  // that no longer exists here -- same reasoning as updateLastReaction()'s
  // own removal branch. Memory only: the row's reactions go with it.
  for( auto it = m_lastReactionByChatId.begin(); it != m_lastReactionByChatId.end(); ++it )
  {
    if( it.value().messageUuid == message_uuid )
    {
      m_lastReactionByChatId.erase( it );
      break;
    }
  }

  // **What has not left never leaves**: an own message still owed to
  // someone stops being owed with its row -- a copy still queued is taken
  // out of the outbox, one already on a socket is no longer retried (the
  // recipient may have it; the local user deleted only their own copy).
  VNumberSet withdrawn_recipients;
  VNumber chat_id = ID_INVALID;
  auto ack_it = m_pendingDeliveryAcks.find( message_uuid );
  if( ack_it != m_pendingDeliveryAcks.end() && ack_it.value().senderId() == ID_LOCAL_USER )
  {
    const ChatMessage chat_message = ack_it.value();
    chat_id = chat_message.groupId();
    for( VNumber recipient_id : chat_message.recipients() )
    {
      const ReceiptState state = chat_message.recipientState( recipient_id );
      if( stopOwingCopy( chat_message, recipient_id ) && state == ReceiptState::Pending )
        withdrawn_recipients.add( recipient_id );
    }
    purgeQueuedReactions( message_uuid, chat_message.recipients() );
    m_pendingDeliveryAcks.erase( ack_it );
    m_pendingDeliveryAckTicksSinceAttempt.remove( message_uuid );
    m_pendingDeliveryAckRelayHops.remove( message_uuid );
    m_defaultChatCopySentAt.remove( message_uuid );
  }

  m_pendingReactionDeliveries.remove( message_uuid );
  forgetOwedVote( message_uuid ); // its row is gone: nothing to vote on, nothing owed
  // An edit or a deletion still owed goes with the row too: its outbox
  // rows go with it in the database.
  if( const auto change_it = m_pendingChangeDeliveries.constFind( message_uuid ); change_it != m_pendingChangeDeliveries.constEnd() )
  {
    purgeQueuedChanges( message_uuid, change_it.value().pendingChangeRecipientIds() );
    m_pendingChangeDeliveries.remove( message_uuid );
  }
  m_pendingChangeTicksSinceAttempt.remove( message_uuid );
  m_copiesLeftBeforeStart.remove( message_uuid );

  if( !withdrawn_recipients.isEmpty() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "deleted own message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) )
                       << "before" << withdrawn_recipients.size() << "copy(ies) left -- withdrawn";
    emit chatMessageRecipientsWithdrawn( chat_id, message_uuid, withdrawn_recipients, ChatMessageWithdrawalReason::DeletedBySender );
  }
}

bool Core::clearChat( VNumber chat_id )
{
  const bool is_chat = chat_id == ID_DEFAULT_CHAT || m_groupManager.findGroup( chat_id ).isValid()
                       || ( chat_id != ID_INVALID && chat_id != ID_LOCAL_USER && m_userManager.findUser( chat_id ).isValid() );
  if( !is_chat )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refused to clear chat id" << chat_id << "-- no such chat";
    return false;
  }

  // What is owed for the chat's messages is forgotten as "delete for me"
  // forgets it, message by message: a copy not yet delivered never leaves,
  // an edit, a deletion or a reaction still owed goes with its message.
  QSet<QUuid> owed;
  for( const QHash<QUuid, ChatMessage>* owed_map : { &m_pendingDeliveryAcks, &m_pendingReactionDeliveries, &m_pendingChangeDeliveries,
                                                       &m_pendingIncomingAttachmentChecks } )
  {
    for( auto it = owed_map->cbegin(); it != owed_map->cend(); ++it )
    {
      if( it.value().groupId() == chat_id )
        owed.insert( it.key() );
    }
  }
  for( const QUuid& message_uuid : std::as_const( owed ) )
  {
    forgetMessageHere( message_uuid );
    m_pendingIncomingAttachmentChecks.remove( message_uuid );
  }

  // The chat's own state: its content goes, what the person decided about
  // the chat itself (mute, archive) stays.
  m_pendingReadAcks.remove( chat_id ); // read receipts owed for messages that are no longer here
  m_pendingReadAckTicksSinceLastEvent.remove( chat_id );
  m_systemLines.remove( chat_id );
  m_lastMessageByChatId.remove( chat_id );
  m_chatIdsWithMessages.remove( chat_id );
  m_lastReactionByChatId.remove( chat_id );
  unpinMessage( chat_id );
  dropChatDraft( chat_id );
  const bool had_unread = m_unreadCounts.take( chat_id ) > 0;
  const bool had_mentions = m_unreadMentionCounts.take( chat_id ) > 0;

  qCDebug( lcCore ) << qPrintable( objectName() ) << "clearing chat id" << chat_id << "--" << owed.size() << "message(s) owed forgotten";
  emit chatClearRequested( chat_id );
  emit chatCleared( chat_id );
  if( had_mentions )
    emit unreadMentionCountChanged( chat_id, 0 );
  if( had_unread )
    emit unreadCountChanged( chat_id, 0 );
  refreshWaitingMessages();
  return true;
}

void Core::mergeChatInto( VNumber from_chat_id, VNumber to_chat_id )
{
  // What was owed to the old identity never reaches it: its copies still waiting fail, as they show in the merged
  // chat; the rest is forgotten as clearChat() forgets it.
  const int failed = failWaitingCopiesTo( from_chat_id );
  QSet<QUuid> owed;
  for( const QHash<QUuid, ChatMessage>* owed_map : { &m_pendingDeliveryAcks, &m_pendingReactionDeliveries, &m_pendingChangeDeliveries } )
  {
    for( auto it = owed_map->cbegin(); it != owed_map->cend(); ++it )
    {
      if( it.value().groupId() == from_chat_id )
        owed.insert( it.key() );
    }
  }
  for( const QUuid& message_uuid : std::as_const( owed ) )
    forgetMessageHere( message_uuid );
  m_pendingReadAcks.remove( from_chat_id );
  m_pendingReadAckTicksSinceLastEvent.remove( from_chat_id );
  m_systemLines.remove( from_chat_id );

  // The newer of the two, as the merged rows will read.
  if( m_lastMessageByChatId.contains( from_chat_id ) )
  {
    ChatMessage last = m_lastMessageByChatId.take( from_chat_id );
    const auto current = m_lastMessageByChatId.constFind( to_chat_id );
    if( current == m_lastMessageByChatId.constEnd() || current->timestamp() < last.timestamp() )
    {
      last.setGroupId( to_chat_id );
      m_lastMessageByChatId.insert( to_chat_id, last );
    }
  }
  if( m_lastReactionByChatId.contains( from_chat_id ) )
  {
    const ChatLastReaction last = m_lastReactionByChatId.take( from_chat_id );
    const auto current = m_lastReactionByChatId.constFind( to_chat_id );
    if( current == m_lastReactionByChatId.constEnd() || current->timestamp < last.timestamp )
      m_lastReactionByChatId.insert( to_chat_id, last );
  }
  if( m_chatIdsWithMessages.remove( from_chat_id ) )
    m_chatIdsWithMessages.insert( to_chat_id );
  const int unread = m_unreadCounts.take( from_chat_id );
  if( unread > 0 )
    m_unreadCounts[ to_chat_id ] += unread;
  const int mentions = m_unreadMentionCounts.take( from_chat_id );
  if( mentions > 0 )
    m_unreadMentionCounts[ to_chat_id ] += mentions;

  // What the person decided about the old chat: kept where the new one has nothing of its own.
  const ChatDraft old_draft = m_chatDrafts.value( from_chat_id );
  dropChatDraft( from_chat_id );
  if( !old_draft.isEmpty() && !m_chatDrafts.contains( to_chat_id ) )
    setChatDraft( to_chat_id, old_draft.text, old_draft.replyTo );
  const QUuid old_pin = pinnedMessageUuid( from_chat_id );
  unpinMessage( from_chat_id );
  if( !old_pin.isNull() && pinnedMessageUuid( to_chat_id ).isNull() )
    pinMessage( to_chat_id, old_pin );
  if( isChatMuted( from_chat_id ) )
  {
    setChatMuted( from_chat_id, false );
    setChatMuted( to_chat_id, true );
  }
  mergeChatKeepMessagesRules( from_chat_id, to_chat_id );
  if( isChatArchivedByHand( from_chat_id ) )
  {
    (void)setChatArchived( from_chat_id, false );
    (void)setChatArchived( to_chat_id, true );
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "chat id" << from_chat_id << "merged into chat id" << to_chat_id << "--" << owed.size()
                     << "message(s) owed forgotten," << failed << "waiting copie(s) failed";
  emit chatMergeRequested( from_chat_id, to_chat_id );
  sweepDueMessages(); // only now: behind the move, or the old chat's messages would be judged without their rule
  emit chatMerged( from_chat_id, to_chat_id );
  if( mentions > 0 )
  {
    emit unreadMentionCountChanged( from_chat_id, 0 );
    emit unreadMentionCountChanged( to_chat_id, m_unreadMentionCounts.value( to_chat_id ) );
  }
  if( unread > 0 )
  {
    emit unreadCountChanged( from_chat_id, 0 );
    emit unreadCountChanged( to_chat_id, m_unreadCounts.value( to_chat_id ) );
  }
  refreshWaitingMessages();
}

void Core::onChatMessagesRemoved( VNumber chat_id, const QList<QUuid>& message_uuids )
{
  // What only a message's uuid names: known now that the database said
  // which messages went. A transfer still running for one of them ends
  // as a cancel ends (its partial file goes); a transfer of a file the
  // person kept is already over and has nothing left here.
  int cancelled = 0;
  for( const QUuid& message_uuid : message_uuids )
  {
    m_writtenHereMessageUuids.remove( message_uuid );
    m_copiesLeftBeforeStart.remove( message_uuid );
    m_defaultChatCopySentAt.remove( message_uuid );
    for( int peers_left = c_maxTransferCancelsPerMessage; peers_left > 0 && isFileTransferTrackedHere( message_uuid ); --peers_left )
    {
      if( !cancelFileTransfer( message_uuid ) )
        break;
      ++cancelled;
    }
  }
  qCDebug( lcCore ) << qPrintable( objectName() ) << "chat id" << chat_id << "cleared:" << message_uuids.size() << "message(s) removed,"
                     << cancelled << "transfer(s) cancelled";
}

void Core::onTransfersRemoved( const QList<FileTransferRecord>& transfers )
{
  for( const FileTransferRecord& transfer : transfers )
  {
    const PeerTransferKey key( transfer.messageId, transfer.peerUuid );
    if( m_activeReceiveTransfers.contains( transfer.messageId ) || m_activeSendTransfers.contains( key ) || m_queuedFileTransferActivations.contains( key ) )
      continue; // it goes on, or its cancel removes its part
    m_pausedFileTransferKeys.remove( key );
    m_pendingIncomingFileOffers.remove( transfer.messageId );
    if( transfer.direction == FileTransferRecord::Direction::Receive && transfer.state != FileTransferState::Completed && !transfer.localPath.isEmpty() )
      emit discardReceiveFileRequested( transfer.messageId, transfer.localPath );
  }
}

bool Core::isFileTransferTrackedHere( const QUuid& message_uuid ) const
{
  return m_activeReceiveTransfers.contains( message_uuid ) || m_pendingIncomingFileOffers.contains( message_uuid )
         || !resolveSendTransferKey( message_uuid, QUuid() ).first.isNull();
}

QUuid Core::pinnedMessageUuid( VNumber chat_id ) const
{
  return m_pinnedMessageByChatId.value( chat_id );
}

void Core::pinMessage( VNumber chat_id, const QUuid& message_uuid )
{
  if( message_uuid.isNull() || m_pinnedMessageByChatId.value( chat_id ) == message_uuid )
    return; // nothing to pin, or already the pinned one -- nothing actually changed

  m_pinnedMessageByChatId[ chat_id ] = message_uuid;
  if( mp_settings )
    PinnedMessageStore::save( *mp_settings, m_pinnedMessageByChatId );

  emit pinnedMessageChanged( chat_id, message_uuid );
}

void Core::unpinMessage( VNumber chat_id )
{
  if( m_pinnedMessageByChatId.remove( chat_id ) == 0 )
    return; // nothing was pinned there

  if( mp_settings )
    PinnedMessageStore::save( *mp_settings, m_pinnedMessageByChatId );

  emit pinnedMessageChanged( chat_id, QUuid() );
}

bool Core::isChatMuted( VNumber chat_id ) const
{
  return m_mutedChatIds.contains( chat_id );
}

QList<VNumber> Core::mutedChatIds() const
{
  QList<VNumber> chat_ids( m_mutedChatIds.cbegin(), m_mutedChatIds.cend() );
  std::ranges::sort( chat_ids );
  return chat_ids;
}

void Core::setChatMuted( VNumber chat_id, bool muted )
{
  if( chat_id == ID_INVALID || m_mutedChatIds.contains( chat_id ) == muted )
    return;

  if( muted )
    m_mutedChatIds.insert( chat_id );
  else
    m_mutedChatIds.remove( chat_id );

  if( mp_settings )
    MutedChatStore::save( *mp_settings, m_mutedChatIds );

  qCDebug( lcCore ) << qPrintable( objectName() ) << ( muted ? "muted" : "unmuted" ) << "chat id" << chat_id;
  emit chatMutedChanged( chat_id, muted );
}

bool Core::isChatArchived( VNumber chat_id ) const
{
  return ChatArchiveRules::isArchived( m_archivedChatIds.contains( chat_id ), chat_id, m_userManager.findUser( chat_id ) );
}

bool Core::isChatArchivedByHand( VNumber chat_id ) const
{
  return m_archivedChatIds.contains( chat_id );
}

QList<VNumber> Core::archivedChatIds() const
{
  QList<VNumber> chat_ids( m_archivedChatIds.cbegin(), m_archivedChatIds.cend() );
  std::ranges::sort( chat_ids );
  return chat_ids;
}

bool Core::setChatArchived( VNumber chat_id, bool archived )
{
  if( chat_id == ID_INVALID || chat_id == ID_LOCAL_USER || chat_id == ID_DEFAULT_CHAT )
    return false;
  if( m_archivedChatIds.contains( chat_id ) == archived )
    return true;

  if( archived )
    m_archivedChatIds.insert( chat_id );
  else
    m_archivedChatIds.remove( chat_id );

  if( mp_settings )
    ArchivedChatStore::save( *mp_settings, m_archivedChatIds );

  qCDebug( lcCore ) << qPrintable( objectName() ) << ( archived ? "archived" : "unarchived" ) << "chat id" << chat_id
                     << "-- archived now:" << isChatArchived( chat_id );
  emit chatArchivedChanged( chat_id, isChatArchived( chat_id ) );
  return true;
}

ChatMessage Core::sendPresetMessage( VNumber chat_id, VNumber preset_id )
{
  m_lastDefaultChatRefusal = DefaultChatRefusal::None;
  m_lastDefaultChatRefusalReason.clear();

  const PresetMessage preset = m_presetMessages.find( preset_id );
  if( preset.id == ID_INVALID )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "cannot send the preset message" << preset_id << "-- there is none";
    return ChatMessage();
  }
  return sendChatMessage( chat_id, preset.text );
}

ChatMessage Core::sendCode( VNumber chat_id, const QString& code, const QString& language )
{
  m_lastDefaultChatRefusal = DefaultChatRefusal::None;
  m_lastDefaultChatRefusalReason.clear();

  if( chat_id == ID_DEFAULT_CHAT )
  {
    m_lastDefaultChatRefusal = DefaultChatRefusal::TextOnly;
    m_lastDefaultChatRefusalReason = QStringLiteral( "%1 takes plain text only: send code in a group or a private chat" ).arg( DefaultChatName::englishTitle() );
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refusing to send code to the room of whoever is online now -- it takes plain text only";
    return ChatMessage();
  }

  const QString text = ChatTextFormat::normalizedCode( code );
  if( text.trimmed().isEmpty() )
    return ChatMessage();

  if( !TextRules::isChatTextWithinLimit( text ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing to send a code of" << text.size() << "characters -- over TextRules::c_maxChatTextLength";
    return ChatMessage();
  }

  if( chat_id == ID_LOCAL_USER )
    return ChatMessage(); // as sendChatMessage(): "messaging yourself" isn't a real chat

  QUuid group_uuid;
  VNumberSet recipients;
  if( !resolveChatParticipants( chat_id, &group_uuid, &recipients ) )
    return ChatMessage();

  const ChatTextFormat text_format = ChatTextFormat::code( language );
  ChatMessage message;
  stampOutgoingMessageUuid( message, group_uuid, recipients );
  message.setGroupId( chat_id );
  message.setSenderId( ID_LOCAL_USER );
  message.setText( text );
  message.setTextFormat( text_format );
  message.setTimestamp( m_chatMessagePlacement.placeWritten( chat_id, m_clockGuard.now() ) );
  message.addRecipients( recipients );

  ChatMessagePayload payload( message.messageUuid(), text, group_uuid, message.timestamp() );
  payload.setTextFormat( text_format );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "sending a code of" << text.size() << "characters to chat id" << chat_id;
  return finishOutgoingChatMessage( message, payload, recipients );
}

void Core::loadSavedChatDrafts( const QList<ChatDraft>& drafts )
{
  for( const ChatDraft& draft : drafts )
  {
    if( draft.isEmpty() )
      continue;
    if( !m_groupManager.findGroup( draft.chatId ).isValid() && !m_userManager.findUser( draft.chatId ).isValid() )
    {
      emit chatDraftRemovalRequested( draft.chatId ); // its chat is gone: the row with it
      continue;
    }
    m_chatDrafts.insert( draft.chatId, draft );
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "loaded" << m_chatDrafts.size() << "chat draft(s) from the database";
}

ChatDraft Core::chatDraft( VNumber chat_id ) const
{
  return m_chatDrafts.value( chat_id );
}

void Core::setChatDraft( VNumber chat_id, const QString& text, const QUuid& reply_to )
{
  if( chat_id == ID_INVALID )
    return;

  ChatDraft draft;
  draft.chatId = chat_id;
  draft.text = text;
  draft.replyTo = reply_to;
  if( draft.isEmpty() )
  {
    dropChatDraft( chat_id );
    return;
  }

  const auto it = m_chatDrafts.constFind( chat_id );
  if( it != m_chatDrafts.constEnd() && it->text == text && it->replyTo == reply_to )
    return;

  draft.updatedAt = m_clockGuard.nowUtc();
  m_chatDrafts.insert( chat_id, draft );
  m_unsavedChatDraftIds.insert( chat_id );
  m_chatDraftSaveTimer.start();
  emit chatDraftChanged( chat_id );
}

void Core::flushChatDraft( VNumber chat_id )
{
  if( !m_unsavedChatDraftIds.remove( chat_id ) )
    return;

  emit chatDraftPersistRequested( m_chatDrafts.value( chat_id ) );
  if( m_unsavedChatDraftIds.isEmpty() )
    m_chatDraftSaveTimer.stop();
}

void Core::flushChatDrafts()
{
  m_chatDraftSaveTimer.stop();
  const QSet<VNumber> chat_ids = std::exchange( m_unsavedChatDraftIds, {} );
  for( VNumber chat_id : chat_ids )
    emit chatDraftPersistRequested( m_chatDrafts.value( chat_id ) );
}

void Core::dropChatDraft( VNumber chat_id )
{
  m_unsavedChatDraftIds.remove( chat_id );
  if( !m_chatDrafts.remove( chat_id ) )
    return;

  emit chatDraftRemovalRequested( chat_id );
  emit chatDraftChanged( chat_id );
}

namespace
{
/** ~8s at TickManager's default ~1000ms interval -- double the compose-side heartbeat interval, a standard safety margin so an ordinary heartbeat gap never trips this. */
constexpr int c_typingExpiryTicks = 8;
} // anonymous namespace

void Core::sendTypingIndicator( VNumber chat_id, ChatActivity activity )
{
  if( chat_id == ID_LOCAL_USER || chat_id == ID_DEFAULT_CHAT )
    return; // never the Default chat -- see this method's own doc comment

  QUuid group_uuid;
  VNumberSet recipients;
  if( !resolveChatParticipants( chat_id, &group_uuid, &recipients ) )
    return;

  const Message wire_message( Message::Type::TypingIndicator, TypingIndicatorPayload( group_uuid, activity ).toByteArray() );
  for( VNumber recipient_id : recipients )
    post( recipient_id, wire_message, SmartOutbox::Kind::Fresh ); // ephemeral: a typing indicator a tick late is worse than none
}

VNumber Core::currentlyTypingInChat( VNumber chat_id ) const
{
  const QList<VNumber> order = m_typingOrderByChatId.value( chat_id );
  return order.isEmpty() ? ID_INVALID : order.last();
}

QList<VNumber> Core::currentlyTypingUsersInChat( VNumber chat_id ) const
{
  return m_typingOrderByChatId.value( chat_id );
}

ChatActivity Core::chatActivityOf( VNumber chat_id, VNumber sender_id ) const
{
  return m_typingActivityByChatId.value( chat_id ).value( sender_id, ChatActivity::Idle );
}

void Core::onTypingIndicatorReceived( VNumber sender_user_id, const Message& message )
{
  bool ok = false;
  const TypingIndicatorPayload payload = TypingIndicatorPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }

  const VNumber chat_id = resolveIncomingChatId( sender_user_id, payload.groupUuid() );
  if( chat_id == ID_INVALID )
    return; // unresolvable/unknown group -- same drop onChatMessageReceived() already applies

  // A group's member only, as for a message: a non-member who knows the group's uuid never shows as typing in it.
  if( !payload.groupUuid().isNull() )
  {
    const Group group = m_groupManager.findGroup( chat_id );
    if( group.groupType() == Group::CustomGroup && !group.hasUser( sender_user_id ) )
      return;
  }

  // Best-effort: over a non-contact's pace it is dropped, never queued -- Idle too, the shown state expires by itself.
  if( isOverStrangerPace( sender_user_id, chat_id, SmartStrangerChatPace::Kind::BestEffort ) )
    return;

  if( payload.activity() == ChatActivity::Idle )
    clearTyping( chat_id, sender_user_id );
  else
    markTyping( chat_id, sender_user_id, payload.activity() );
}

void Core::markTyping( VNumber chat_id, VNumber sender_id, ChatActivity activity )
{
  QHash<VNumber, int>& senders = m_typingTicksSinceLastSignal[ chat_id ];
  const bool is_new = !senders.contains( sender_id );
  senders[ sender_id ] = 0;

  ChatActivity& current_activity = m_typingActivityByChatId[ chat_id ][ sender_id ];
  const bool is_switch = !is_new && current_activity != activity;
  current_activity = activity;

  if( !is_new && !is_switch )
    return; // a refresh ping of the same activity -- counter reset above is all that's needed

  if( is_new )
    m_typingOrderByChatId[ chat_id ].append( sender_id );
  emit typingStateChanged( chat_id, sender_id, activity );
}

void Core::clearTyping( VNumber chat_id, VNumber sender_id )
{
  const auto chat_it = m_typingTicksSinceLastSignal.find( chat_id );
  if( chat_it == m_typingTicksSinceLastSignal.end() || chat_it->remove( sender_id ) == 0 )
    return; // wasn't marked as typing there -- nothing to clear

  if( chat_it->isEmpty() )
    m_typingTicksSinceLastSignal.erase( chat_it );

  QHash<VNumber, ChatActivity>& activities = m_typingActivityByChatId[ chat_id ];
  activities.remove( sender_id );
  if( activities.isEmpty() )
    m_typingActivityByChatId.remove( chat_id );

  QList<VNumber>& order = m_typingOrderByChatId[ chat_id ];
  order.removeAll( sender_id );
  if( order.isEmpty() )
    m_typingOrderByChatId.remove( chat_id );

  emit typingStateChanged( chat_id, sender_id, ChatActivity::Idle );
}

void Core::expireStaleTypingIndicators()
{
  // Snapshotted first: clearTyping() below can erase a chat_id's own
  // entry entirely (once its last sender expires), which would otherwise
  // invalidate an iterator still walking the live hash.
  const QList<VNumber> chat_ids = m_typingTicksSinceLastSignal.keys();

  for( VNumber chat_id : chat_ids )
  {
    const auto chat_it = m_typingTicksSinceLastSignal.find( chat_id );
    if( chat_it == m_typingTicksSinceLastSignal.end() )
      continue; // already cleared out by an earlier chat_id's own expiry this same sweep (can't happen today -- entries are per-chat -- but cheap to guard)

    QList<VNumber> expired_senders;
    for( auto sender_it = chat_it->begin(); sender_it != chat_it->end(); ++sender_it )
    {
      if( ++sender_it.value() >= c_typingExpiryTicks )
        expired_senders.append( sender_it.key() );
    }

    for( VNumber sender_id : expired_senders )
      clearTyping( chat_id, sender_id );
  }
}

void Core::clearTypingForDisconnectedUser( VNumber user_id )
{
  const QList<VNumber> chat_ids = m_typingTicksSinceLastSignal.keys();
  for( VNumber chat_id : chat_ids )
    clearTyping( chat_id, user_id ); // a silent no-op if user_id wasn't typing in chat_id -- see clearTyping()'s own guard
}

ChatMessage Core::finishOutgoingChatMessage( ChatMessage message, const ChatMessagePayload& payload, const VNumberSet& recipients )
{
  const Message wire_message( Message::Type::ChatMessage, payload.toByteArray() );

  trackOutgoingChatMessage( message, recipients );

  // **The message is announced before it is written, not after.** The
  // write now happens inside post(, SmartOutbox::Kind::Fresh ) and emits chatMessageAdded
  // itself the moment a recipient turns Sent
  // (markChatMessageSentIfTracked): announcing afterwards would show the
  // UI a receipt for a message it had never been told about, and then
  // the message. While the tick did the sending, the two could not race.
  emit chatMessageAdded( message );

  for( VNumber recipient_id : recipients )
    post( recipient_id, wire_message, SmartOutbox::Kind::Fresh );
  // A contact with no link but a way over the mesh gets the compact form too; the room, whoever hears it on the air.
  if( message.groupId() == ID_DEFAULT_CHAT )
    floodBeepOverMesh( message );
  else if( recipients.size() == 1 )
    (void)sendNewTextOverMesh( message, false );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "sent chat message" << qPrintable( message.messageUuid().toString( QUuid::WithoutBraces ) ) << "to chat id" << message.groupId();

  refreshWaitingMessages();
  return message;
}

void Core::trackOutgoingChatMessage( const ChatMessage& message, const VNumberSet& recipients )
{
  // **Tracked before sent, not after.** post() with SmartOutbox::Kind::Fresh
  // writes it to a reachable recipient *inside* that call, and the write
  // runs markChatMessageSentIfTracked(), which reads exactly this map, so
  // the map must already hold the message.
  if( !recipients.isEmpty() )
  {
    m_pendingDeliveryAcks.insert( message.messageUuid(), message );
    if( message.groupId() == ID_DEFAULT_CHAT )
      m_defaultChatCopySentAt.insert( message.messageUuid(), m_monotonicClock.elapsed() ); // judged by failLateDefaultChatCopies()
  }

  m_chatIdsWithMessages.insert( message.groupId() );
  m_lastMessageByChatId[ message.groupId() ] = message;
  for( VNumber recipient_id : recipients )
    noteInHistory( recipient_id ); // erasing them would leave our copy's receipt naming nobody
}

int Core::maxDefaultChatTextBytes() const
{
  const bool may_go_over_mesh = !isBluetoothTurnedOff() && ( isBluetoothAlwaysOnEnabled() || m_bluetoothSearchUnderWay );
  return may_go_over_mesh ? TextRules::c_maxMeshBeepUtf8Bytes : TextRules::c_maxDefaultChatUtf8Bytes;
}

void Core::noteDefaultChatTextLimit()
{
  const int max_bytes = maxDefaultChatTextBytes();
  if( max_bytes == m_toldDefaultChatTextBytes )
    return;
  m_toldDefaultChatTextBytes = max_bytes;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "a message to the room of whoever is online now may hold" << max_bytes << "bytes from now on";
  emit maxDefaultChatTextBytesChanged( max_bytes );
}

int Core::defaultChatReach() const
{
  return m_userManager.localUser().preferences().participatesInDefaultChat() ? m_defaultChatCap.onlineUsers() : 0;
}

void Core::refreshDefaultChatCap()
{
  QUuid group_uuid;
  VNumberSet recipients;
  resolveChatParticipants( ID_DEFAULT_CHAT, &group_uuid, &recipients ); // never fails for the default chat

  const bool flipped = m_defaultChatCap.noteOnlineUsers( static_cast<int>( recipients.size() ) );
  const VNumberSet reachable = m_userManager.localUser().preferences().participatesInDefaultChat() ? recipients : VNumberSet();
  const bool reach_changed = reachable != m_defaultChatReachableUsers;
  m_defaultChatReachableUsers = reachable;
  const int reach = defaultChatReach();

  const bool allowed = m_defaultChatCap.maySend();
  const int peak = m_defaultChatCap.onlineUsersPeak();
  if( flipped )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "room of whoever is online now:" << ( allowed ? "sending allowed again" : "sending refused" )
                       << "--" << peak << "people online at the recent peak, cap" << m_defaultChatConfig.maxOnlineUsers
                       << "resume" << m_defaultChatConfig.resumeOnlineUsers;

  if( flipped )
    emit defaultChatSendingChanged( allowed, peak, m_defaultChatCap.refusalReason() );
  if( reach_changed )
    emit defaultChatReachChanged( reach );
}

bool Core::stopOwingCopy( const ChatMessage& chat_message, VNumber recipient_id )
{
  const ReceiptState state = chat_message.recipientState( recipient_id );
  if( !chat_message.recipients().contains( recipient_id ) || ( state != ReceiptState::Pending && state != ReceiptState::Sent ) )
    return false; // delivered or read already, failed, or never a recipient: nothing is owed

  const QUuid message_uuid = chat_message.messageUuid();
  m_outbox.removeIf( recipient_id, [ &message_uuid ]( const Message& queued )
  {
    if( queued.type() != Message::Type::ChatMessage )
      return false;
    bool ok = false;
    const ChatMessagePayload payload = ChatMessagePayload::fromByteArray( queued.data(), &ok );
    return ok && payload.messageUuid() == message_uuid;
  } );

  m_pendingDeliveryAckTicksSinceAttempt[ message_uuid ].remove( recipient_id );
  m_pendingDeliveryAckRelayHops[ message_uuid ].remove( recipient_id );
  return true;
}

bool Core::dropUndeliveredCopy( ChatMessage& chat_message, VNumber recipient_id )
{
  if( !stopOwingCopy( chat_message, recipient_id ) )
    return false;

  chat_message.removeRecipient( recipient_id );
  return true;
}

bool Core::failUndeliveredCopy( ChatMessage& chat_message, VNumber recipient_id )
{
  if( !stopOwingCopy( chat_message, recipient_id ) )
    return false;

  chat_message.updateRecipientState( recipient_id, ReceiptState::Failed );
  return true;
}

void Core::announceReceipt( const ChatMessage& chat_message, VNumber recipient_id, ChatMessageReceiptReason reason )
{
  const RecipientInfo info = chat_message.recipientInfo( recipient_id );
  QDateTime at = m_clockGuard.nowUtc(); // a dispatch and a failure happen now
  if( info.state == ReceiptState::Read && info.readTimestamp.isValid() )
    at = info.readTimestamp;
  else if( info.state == ReceiptState::Delivered && info.deliveryTimestamp.isValid() )
    at = info.deliveryTimestamp;

  auto last_it = m_lastMessageByChatId.find( chat_message.groupId() );
  if( last_it != m_lastMessageByChatId.end() && last_it.value().messageUuid() == chat_message.messageUuid() )
    last_it.value().restoreRecipientInfo( info );

  emit chatMessageReceiptChanged( chat_message.groupId(), chat_message.messageUuid(), recipient_id, info.state, at, reason,
                                  ChatMessageReceiptSummary::of( chat_message ) );
}

bool Core::isCopyStillOwed( const ChatMessage& chat_message )
{
  for( VNumber recipient_id : chat_message.recipients() )
  {
    const ReceiptState state = chat_message.recipientState( recipient_id );
    if( recipient_id != ID_LOCAL_USER && ( state == ReceiptState::Pending || state == ReceiptState::Sent ) )
      return true;
  }
  return false;
}

QHash<VNumber, std::pair<int, QList<VNumber>>> Core::currentWaitingMessages() const
{
  // The recipients gathered in a set per chat, listed and sorted once at
  // the end: every waiting message of a big group names the same members.
  QHash<VNumber, std::pair<int, QSet<VNumber>>> gathered;
  for( const ChatMessage& chat_message : m_pendingDeliveryAcks )
  {
    if( chat_message.senderId() != ID_LOCAL_USER || chat_message.groupId() == ID_DEFAULT_CHAT )
      continue;

    bool waits = false;
    for( VNumber recipient_id : chat_message.recipients() )
    {
      const ReceiptState state = chat_message.recipientState( recipient_id );
      if( recipient_id == ID_LOCAL_USER || ( state != ReceiptState::Pending && state != ReceiptState::Sent ) )
        continue;
      gathered[ chat_message.groupId() ].second.insert( recipient_id );
      waits = true;
    }
    if( waits )
      ++gathered[ chat_message.groupId() ].first;
  }
  QHash<VNumber, std::pair<int, QList<VNumber>>> waiting;
  waiting.reserve( gathered.size() );
  for( auto it = gathered.cbegin(); it != gathered.cend(); ++it )
  {
    QList<VNumber> recipient_ids( it.value().second.cbegin(), it.value().second.cend() );
    std::sort( recipient_ids.begin(), recipient_ids.end() );
    waiting.insert( it.key(), { it.value().first, recipient_ids } );
  }
  return waiting;
}

WaitingMessages Core::waitingMessagesIn( VNumber chat_id ) const
{
  WaitingMessages waiting;
  if( chat_id == ID_DEFAULT_CHAT )
    return waiting;

  SmartWaitingReason::Facts facts;
  facts.networkDown = !m_networkMonitor.isOnline() || !isNetworkStarted() || !m_connectionProblemInterfaces.isEmpty();

  // In the order the messages were written: the oldest message's recipients first.
  QList<const ChatMessage*> messages;
  for( const ChatMessage& chat_message : m_pendingDeliveryAcks )
  {
    if( chat_message.senderId() == ID_LOCAL_USER && chat_message.groupId() == chat_id && isCopyStillOwed( chat_message ) )
      messages.append( &chat_message );
  }
  // The messages are held in a hash: of equal stamps the saved one (its row id) first, then by uuid -- the same list every time.
  std::sort( messages.begin(), messages.end(), []( const ChatMessage* a, const ChatMessage* b )
  {
    if( a->timestamp() != b->timestamp() )
      return a->timestamp() < b->timestamp();
    if( a->id() != b->id() )
      return a->id() < b->id();
    return a->messageUuid() < b->messageUuid();
  } );

  waiting.messageCount = static_cast<int>( messages.size() );
  QSet<VNumber> listed; // a set beside the list: every message of a big group names the same members
  for( const ChatMessage* chat_message : std::as_const( messages ) )
  {
    for( VNumber recipient_id : chat_message->recipients() )
    {
      const ReceiptState state = chat_message->recipientState( recipient_id );
      if( recipient_id == ID_LOCAL_USER || ( state != ReceiptState::Pending && state != ReceiptState::Sent ) )
        continue;
      if( listed.contains( recipient_id ) )
        continue;
      listed.insert( recipient_id );

      const User user = m_userManager.findUser( recipient_id );
      facts.keyChangeUnconfirmed = user.isE2eKeyChangeUnconfirmed();
      facts.outOfSight = isUserKnownOutOfSight( recipient_id );
      facts.online = user.status() == User::Online;
      facts.reachedByRelay = !facts.online && relayHopFor( recipient_id ) != ID_INVALID;
      WaitingRecipient waiting_recipient;
      waiting_recipient.userId = recipient_id;
      waiting_recipient.reason = SmartWaitingReason::judge( facts );
      if( waiting_recipient.reason == WaitingReason::Offline )
        waiting_recipient.offlineSince = user.lastConnection();
      waiting.recipients.append( waiting_recipient );
    }
  }
  return waiting;
}

QList<VNumber> Core::chatsWithWaitingMessages() const
{
  return m_waitingMessagesByChat.keys();
}

int Core::waitingMessageCount( VNumber chat_id ) const
{
  return m_waitingMessagesByChat.value( chat_id ).first;
}

void Core::refreshWaitingMessages()
{
  const QHash<VNumber, std::pair<int, QList<VNumber>>> now = currentWaitingMessages();
  QList<VNumber> changed;
  for( auto it = now.cbegin(); it != now.cend(); ++it )
  {
    if( m_waitingMessagesByChat.value( it.key() ) != it.value() )
      changed.append( it.key() );
  }
  for( auto it = m_waitingMessagesByChat.cbegin(); it != m_waitingMessagesByChat.cend(); ++it )
  {
    if( !now.contains( it.key() ) )
      changed.append( it.key() );
  }
  if( changed.isEmpty() )
    return;

  m_waitingMessagesByChat = now;
  for( VNumber chat_id : std::as_const( changed ) )
    emit waitingMessagesChanged( chat_id );
}

void Core::sendChatMessageAgain( const QUuid& message_uuid )
{
  if( message_uuid.isNull() )
    return;

  emit ownResendLookupRequested( message_uuid );
}

void Core::onOwnResendLookupCompleted( const QUuid& message_uuid, const QList<ChatMessage>& messages )
{
  if( messages.isEmpty() )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "cannot send message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) ) << "again: not found";
    return;
  }

  const auto tracked_it = m_pendingDeliveryAcks.constFind( message_uuid );
  ChatMessage chat_message = tracked_it != m_pendingDeliveryAcks.constEnd() ? tracked_it.value() : withResidentReceipts( messages.first() );
  if( chat_message.senderId() != ID_LOCAL_USER || chat_message.groupId() == ID_DEFAULT_CHAT || chat_message.isDeleted() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "does not send message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) )
                       << "again: not an own message outside the room, or deleted for everyone";
    return;
  }

  VNumberSet again;
  for( VNumber recipient_id : chat_message.recipients() )
  {
    if( recipient_id == ID_LOCAL_USER || chat_message.recipientState( recipient_id ) != ReceiptState::Failed )
      continue;
    if( !m_userManager.findUser( recipient_id ).isValid() )
      continue; // erased since: nobody to send it to
    chat_message.updateRecipientState( recipient_id, ReceiptState::Pending );
    again.add( recipient_id );
  }
  if( again.isEmpty() )
    return;

  // Tracked before sent, as finishOutgoingChatMessage() does: a Fresh post
  // writes to a reachable recipient inside the call and reads this map.
  m_pendingDeliveryAcks.insert( message_uuid, chat_message );
  const Message wire_message( Message::Type::ChatMessage, outgoingChatMessagePayload( chat_message ).toByteArray() );
  for( VNumber recipient_id : again )
    announceReceipt( chat_message, recipient_id );
  for( VNumber recipient_id : again )
    post( recipient_id, wire_message, SmartOutbox::Kind::Fresh );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "sends message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) )
                     << "again to" << again.size() << "recipient(s)";
  refreshWaitingMessages();
}

bool Core::withdrawUndeliveredChatMessage( VNumber recipient_id, const QUuid& message_uuid )
{
  auto message_it = m_pendingDeliveryAcks.find( message_uuid );
  if( message_it == m_pendingDeliveryAcks.end() )
    return false; // delivered to everybody already, or never ours
  ChatMessage& chat_message = message_it.value();
  if( !dropUndeliveredCopy( chat_message, recipient_id ) )
    return false;

  const VNumber chat_id = chat_message.groupId(); // written without that recipient, so a restart never queues the copy again
  if( !isCopyStillOwed( chat_message ) )
  {
    m_pendingDeliveryAcks.erase( message_it );
    m_pendingDeliveryAckTicksSinceAttempt.remove( message_uuid );
    m_pendingDeliveryAckRelayHops.remove( message_uuid );
    m_defaultChatCopySentAt.remove( message_uuid );
  }
  auto last_it = m_lastMessageByChatId.find( chat_id );
  if( last_it != m_lastMessageByChatId.end() && last_it.value().messageUuid() == message_uuid )
    last_it.value().removeRecipient( recipient_id );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "withdrew the undelivered copy of message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) ) << "for user id" << recipient_id;
  emit chatMessageRecipientsWithdrawn( chat_id, message_uuid, VNumberSet{ recipient_id }, ChatMessageWithdrawalReason::InvitationExpired );
  return true;
}

void Core::failLateDefaultChatCopies()
{
  if( m_defaultChatCopySentAt.isEmpty() )
    return;

  const qint64 now_msecs = m_monotonicClock.elapsed();
  QList<QUuid> finished;
  QList<std::pair<ChatMessage, VNumberSet>> to_announce; // announced after the loop: a slot re-entering Core must never meet a live iterator
  for( auto it = m_defaultChatCopySentAt.cbegin(); it != m_defaultChatCopySentAt.cend(); ++it )
  {
    auto message_it = m_pendingDeliveryAcks.find( it.key() );
    if( message_it == m_pendingDeliveryAcks.end() )
    {
      finished.append( it.key() ); // every copy settled since: nothing left to judge
      continue;
    }

    if( now_msecs - it.value() < m_defaultChatConfig.copyDeadlineMsecs )
      continue;

    ChatMessage& chat_message = message_it.value();
    VNumberSet failed_recipients;
    for( VNumber recipient_id : chat_message.recipients() )
    {
      if( failUndeliveredCopy( chat_message, recipient_id ) )
        failed_recipients.add( recipient_id );
    }

    // Every copy is Delivered or Failed now: the message stops being
    // tracked, and an ack arriving later finds nothing to change.
    finished.append( it.key() );
    if( !failed_recipients.isEmpty() )
    {
      m_networkStats.noteDefaultChatCopiesFailed( static_cast<int>( failed_recipients.size() ) );
      qCDebug( lcCore ) << qPrintable( objectName() ) << "room of whoever is online now: message" << qPrintable( it.key().toString( QUuid::WithoutBraces ) )
                         << "--" << failed_recipients.size() << "copy(ies) still unacknowledged after" << ( now_msecs - it.value() ) << "ms, not delivered";
      to_announce.append( { chat_message, failed_recipients } ); // written with them Failed, so a restart has nothing to look at
    }
    m_pendingDeliveryAcks.erase( message_it );
    m_pendingDeliveryAckTicksSinceAttempt.remove( it.key() );
    m_pendingDeliveryAckRelayHops.remove( it.key() );
  }

  for( const QUuid& message_uuid : finished )
    m_defaultChatCopySentAt.remove( message_uuid );

  for( const auto& [ chat_message, failed_recipients ] : std::as_const( to_announce ) )
  {
    for( VNumber recipient_id : failed_recipients )
      announceReceipt( chat_message, recipient_id, ChatMessageReceiptReason::NotDeliveredInTime );
  }
}

void Core::withdrawGroupCopiesOutOfSight()
{
  int withdrawn = 0;
  QHash<VNumber, bool> out_of_sight; // each recipient judged once
  QList<QUuid> finished;
  QList<std::pair<ChatMessage, VNumberSet>> to_announce; // announced after the loops -- see failLateDefaultChatCopies()
  for( auto it = m_pendingDeliveryAcks.begin(); it != m_pendingDeliveryAcks.end(); ++it )
  {
    ChatMessage& chat_message = it.value();
    if( chat_message.senderId() != ID_LOCAL_USER )
      continue;
    const VNumber chat_id = chat_message.groupId();
    const Group group = chat_id == ID_DEFAULT_CHAT ? Group() : m_groupManager.findGroup( chat_id );
    if( chat_id != ID_DEFAULT_CHAT && group.groupType() != Group::CustomGroup )
      continue; // a private chat's message waits for the two to see each other again

    VNumberSet withdrawn_recipients;
    for( VNumber recipient_id : chat_message.recipients() )
    {
      auto judged = out_of_sight.find( recipient_id );
      if( judged == out_of_sight.end() )
        judged = out_of_sight.insert( recipient_id, isOutOfSightByOwnWord( recipient_id ) );
      if( ( judged.value() || isLegacyMemberInDoubt( group, recipient_id ) ) && dropUndeliveredCopy( chat_message, recipient_id ) )
      {
        ++withdrawn;
        withdrawn_recipients.add( recipient_id );
      }
    }
    if( withdrawn_recipients.isEmpty() )
      continue;

    to_announce.append( { chat_message, withdrawn_recipients } ); // written without them
    if( !isCopyStillOwed( chat_message ) )
      finished.append( it.key() );
  }

  for( const QUuid& message_uuid : finished )
  {
    m_pendingDeliveryAcks.remove( message_uuid );
    m_pendingDeliveryAckTicksSinceAttempt.remove( message_uuid );
    m_pendingDeliveryAckRelayHops.remove( message_uuid );
    m_defaultChatCopySentAt.remove( message_uuid );
  }

  if( withdrawn == 0 )
    return;

  m_networkStats.noteGroupCopiesWithdrawnOutOfSight( withdrawn );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "withdrew" << withdrawn << "undelivered group message copy(ies) -- their members are out of sight, or a 5.x person nobody can name";

  for( const auto& [ chat_message, withdrawn_recipients ] : std::as_const( to_announce ) )
  {
    auto last_it = m_lastMessageByChatId.find( chat_message.groupId() );
    if( last_it != m_lastMessageByChatId.end() && last_it.value().messageUuid() == chat_message.messageUuid() )
    {
      for( VNumber recipient_id : withdrawn_recipients )
        last_it.value().removeRecipient( recipient_id );
    }
    emit chatMessageRecipientsWithdrawn( chat_message.groupId(), chat_message.messageUuid(), withdrawn_recipients, ChatMessageWithdrawalReason::OutOfSight );
  }
}

QUuid Core::requestChatHistory( VNumber chat_id, VNumber oldest_message_id, int limit, const QUuid& request_id )
{
  if( !takesChatHistoryRequest( chat_id ) )
    return QUuid(); // same rejection as sendChatMessage(), see this method's own doc comment

  if( !request_id.isNull() && m_historyRequestsInFlight.contains( request_id ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing a history request under id" << qPrintable( request_id.toString( QUuid::WithoutBraces ) ) << "-- one is in flight under it";
    return QUuid();
  }
  if( !request_id.isNull() )
    m_historyRequestsInFlight.insert( request_id );
  const QUuid id = request_id.isNull() ? QUuid::createUuid() : request_id;
  emit chatHistoryRequested( id, chat_id, oldest_message_id, limit );
  return id;
}

QUuid Core::requestChatHistoryUntil( VNumber chat_id, VNumber oldest_message_id, const QUuid& message_uuid, const QUuid& request_id )
{
  if( !takesChatHistoryUntilRequest( chat_id, message_uuid ) )
    return QUuid(); // same rejection as requestChatHistory()

  if( !request_id.isNull() && m_historyRequestsInFlight.contains( request_id ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing a history request under id" << qPrintable( request_id.toString( QUuid::WithoutBraces ) ) << "-- one is in flight under it";
    return QUuid();
  }
  if( !request_id.isNull() )
    m_historyRequestsInFlight.insert( request_id );
  const QUuid id = request_id.isNull() ? QUuid::createUuid() : request_id;
  emit chatHistoryUntilRequested( id, chat_id, oldest_message_id, message_uuid );
  return id;
}

bool Core::takesChatHistoryUntilRequest( VNumber chat_id, const QUuid& message_uuid ) noexcept
{
  return takesChatHistoryRequest( chat_id ) && !message_uuid.isNull();
}

VNumberSet Core::chatSearchSenderIds( VNumber chat_id, const ChatTextSearch& search ) const
{
  return ChatHistorySearch::senderIds( chat_id, search, CoreChatFactsSource( *this ) );
}

QUuid Core::requestChatSearch( VNumber chat_id, const ChatTextSearch& search, VNumber before_message_id, const QUuid& request_id )
{
  if( !takesChatSearchRequest( chat_id, search ) )
    return QUuid();

  if( !request_id.isNull() && request_id == m_chatSearchInFlight )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing a search under id" << qPrintable( request_id.toString( QUuid::WithoutBraces ) ) << "-- one is running under it";
    return QUuid();
  }
  m_chatSearchInFlight = request_id; // one search at a time: this one supersedes any running
  const QUuid id = request_id.isNull() ? QUuid::createUuid() : request_id;
  emit chatSearchRequested( id, chat_id, search, chatSearchSenderIds( chat_id, search ), before_message_id );
  return id;
}

bool Core::takesChatSearchRequest( VNumber chat_id, const ChatTextSearch& search )
{
  return takesChatHistoryRequest( chat_id ) && chat_id != ID_INVALID && search.isValid();
}

void Core::cancelChatSearch( const QUuid& request_id )
{
  if( request_id == m_chatSearchInFlight )
    m_chatSearchInFlight = QUuid();
  if( !request_id.isNull() )
    emit chatSearchCancelRequested( request_id );
}

void Core::markChatRead( VNumber chat_id )
{
  if( chat_id == ID_LOCAL_USER )
    return; // same rejection as sendChatMessage()/requestChatHistory(), see their own doc comments

  emit chatReadMarkRequested( chat_id, m_clockGuard.nowUtc() );
}

void Core::markMessageRead( VNumber chat_id, const QUuid& message_uuid )
{
  if( chat_id == ID_LOCAL_USER || message_uuid.isNull() )
    return; // same rejection shape as markChatRead()/sendChatMessage(), see their own doc comments

  emit messageReadMarkRequested( chat_id, message_uuid, m_clockGuard.nowUtc() );
}

void Core::onChatMessageReceived( VNumber sender_user_id, const Message& message )
{
  // No isUserBlocked() check here -- onMessageReceived()'s own dispatch is
  // the single choke point for that now, covering every Message::Type
  // (this one included) whether received directly or relayed.
  bool ok = false;
  ChatMessagePayload payload = ChatMessagePayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }

  // **Cut and kept, never dropped**: this build never sends a text over the
  // limit (sendChatMessage() refuses it), a later one may, and a dropped
  // message leaves its sender without a receipt. Not marked as cut.
  if( !TextRules::isChatTextWithinLimit( payload.text() ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "cutting a ChatMessage of" << payload.text().size() << "characters from user id" << sender_user_id << "to TextRules::c_maxChatTextLength";
    payload.setText( TextRules::cutToChatTextLimit( payload.text() ) );
    QList<ChatMention> mentions = payload.mentions();
    mentions.removeIf( [ &payload ]( const ChatMention& mention ) { return !mention.fitsText( payload.text() ); } );
    payload.setMentions( mentions );
  }

  const VNumber group_id = resolveIncomingChatId( sender_user_id, payload.groupUuid() );
  if( group_id == ID_INVALID )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "discarding a ChatMessage message for an unknown group from user id" << sender_user_id;
    return;
  }

  // Default-chat symmetric counterpart of the CustomGroup "not a current
  // member" check just below -- GroupManager unconditionally keeps
  // ID_LOCAL_USER in the Default group's own usersId() (so a remote peer's
  // membership bookkeeping is never disturbed by this purely local
  // preference), so group.hasUser( ID_LOCAL_USER ) can never be false here
  // the way it can for a CustomGroup; the local preference itself is the
  // only signal. A stale or non-compliant peer that kept routing here after
  // this installation's own UserPreferences{ participatesInDefaultChat =
  // false } update (Core::updateLocalPreferences()) is silently dropped,
  // never acknowledged or replied to -- unlike rejectStrayGroupMessage(),
  // sending a corrective Group snapshot back makes no sense for a group
  // that is never gossiped/versioned in the first place.
  if( group_id == ID_DEFAULT_CHAT && !m_userManager.localUser().preferences().participatesInDefaultChat() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "silently discarding a ChatMessage for the Default chat from user id" << sender_user_id << "-- local participatesInDefaultChat is off";
    return;
  }

  // **The room's pace, on arrival**: a sender over it is dropped and never
  // acknowledged, so its writer sees "not delivered" -- which is the truth.
  // A retry of a message still waiting for its save is not a new one, and
  // one already stored gives its token back (onChatMessageSaved()).
  if( group_id == ID_DEFAULT_CHAT && !m_inbox.contains( payload.messageUuid() ) )
  {
    bool sender_is_legacy = false;
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
    sender_is_legacy = m_userManager.findUser( sender_user_id ).isLegacy(); // reached through the bridge right now: BeeBEEP 5's numbers
#endif
    if( !m_defaultChatPace.trySpend( sender_user_id, sender_is_legacy ) )
    {
      m_networkStats.noteDefaultChatPaceDropped();
      qCDebug( lcCore ) << qPrintable( objectName() ) << "dropping a message to the room of whoever is online now from user id" << sender_user_id
                         << ( sender_is_legacy ? "-- over the pace of BeeBEEP 5" : "-- over the pace" );
      return;
    }
  }

  // **A non-contact's private chat, on arrival**: over its pace, dropped
  // and never acknowledged -- its sender's outbox sends it again, so it is
  // delayed, not lost. A retry of a message still waiting for its save is
  // not a new one, and one already stored gives its token back.
  if( !m_inbox.contains( payload.messageUuid() ) && isOverStrangerPace( sender_user_id, group_id, SmartStrangerChatPace::Kind::Acked ) )
    return;

  if( !payload.groupUuid().isNull() )
  {
    const Group group = m_groupManager.findGroup( group_id );
    if( group.isValid() && group.groupType() == Group::CustomGroup && !group.hasUser( sender_user_id ) )
    {
      rejectStrayGroupMessage( sender_user_id, group );
      return;
    }
  }

  ChatMessage chat_message;
  chat_message.setMessageUuid( payload.messageUuid() );
  chat_message.setGroupId( group_id );
  chat_message.setSenderId( sender_user_id );
  chat_message.setText( payload.text() );
  // Never the sender's own date: this machine's clock at arrival, less
  // the age the sender's one clock measured between writing and
  // transmitting (SmartChatMessagePlacement).
  chat_message.setTimestamp( m_chatMessagePlacement.placeReceived( group_id, m_clockGuard.now(), message.transmissionTime(), payload.timestamp() ) );
  chat_message.setAutoResponse( payload.isAutoResponse() );
  // The file's name is the peer's: from here on it is one that can only name a file inside the folder it is saved in, on both roads.
  ChatMessageAttachment attachment = payload.attachment();
  if( !attachment.fileName.isEmpty() )
  {
    const QString safe_name = RemoteFileName::sanitized( attachment.fileName );
    if( safe_name != attachment.fileName )
      qCWarning( lcCore ) << qPrintable( objectName() ) << "a received file's name" << qPrintable( LogText::file( payload.messageUuid(), attachment.fileName ) ) << "is kept as" << qPrintable( LogText::file( payload.messageUuid(), safe_name ) );
    attachment.fileName = safe_name;
  }
  // A voice note past what any recording can weigh is a file: it waits for the person instead of downloading by
  // itself and being read whole into memory for the vault. Here, before it is stored, so the bubble says the same.
  FileSizeType voice_cap = ChatMessageAttachment::c_maxVoiceMessageBytes;
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( m_userManager.findUser( sender_user_id ).isLegacy() )
    voice_cap = ChatMessageAttachment::c_maxLegacyVoiceMessageBytes;
#endif
  if( attachment.isVoiceMessage && attachment.fileSize > voice_cap )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "a voice message of" << attachment.fileSize << "bytes from user id" << sender_user_id
                         << "is over the" << voice_cap << "bytes any recording can weigh -- offered as an ordinary file";
    attachment.isVoiceMessage = false;
    attachment.durationMs = 0;
    attachment.waveform.clear();
  }
  chat_message.setAttachment( attachment );

  // A reply in the room names the quoted message only: the quotation is
  // built from our own copy of it (onQuotedMessageLookupCompleted()).
  if( payload.isReply() && group_id == ID_DEFAULT_CHAT )
  {
    chat_message.setReplyToMessageUuid( payload.replyToMessageUuid() );
  }
  else if( payload.isReply() )
  {
    chat_message.setReplyToMessageUuid( payload.replyToMessageUuid() );
    // **Resolved, never minted**: a peer names any uuid it likes here, and a
    // row per uuid would let it fill the user table. Nobody known keeps the
    // uuid alone, resolved again whenever the quotation is read.
    const User quoted_sender = m_userManager.findUserByUuid( payload.replyToSenderUuid() );
    if( quoted_sender.isValid() )
    {
      chat_message.setReplyToSenderId( quoted_sender.id() );
      noteInHistory( quoted_sender.id() ); // the quotation names them
    }
    else
      chat_message.setReplyToSenderUuid( payload.replyToSenderUuid() );
    chat_message.setReplyToTextExcerpt( payload.replyToTextExcerpt() );
    chat_message.setReplyToAttachment( payload.replyToAttachment() );
  }

  if( payload.isForwarded() )
  {
    const User original_sender = m_userManager.findUserByUuid( payload.forwardedFromSenderUuid() ); // resolved, never minted, as a quotation's
    if( original_sender.isValid() )
    {
      chat_message.setForwardedFromSenderId( original_sender.id() );
      noteInHistory( original_sender.id() ); // the forward names them
    }
    else
      chat_message.setForwardedFromSenderUuid( payload.forwardedFromSenderUuid() );
    chat_message.setForwardedFromSenderName( payload.forwardedFromSenderName() );
  }

  // Code is never read as prose: no mention taken from it, its line endings LF whoever sent it.
  chat_message.setTextFormat( payload.textFormat() );
  chat_message.setNewerWire( payload.newerWire() ); // a newer sender's blocks, kept for a later build, never re-sent
  if( chat_message.isCode() )
    chat_message.setText( ChatTextFormat::normalizedCode( payload.text() ) );
  else
    takeReceivedMentions( chat_message, payload.mentions() );
  chat_message.setEditedAt( payload.editedAt() );
  if( payload.editedAt().isValid() ) // a copy that left after an edit: the edit shown on our clock, as placeChange() places one
    chat_message.setChangeShownAt( m_chatMessagePlacement.placeChange( m_clockGuard.now(), message.transmissionTime(), payload.editedAt(), chat_message.timestamp() ) );

  // An invitation belongs to the private chat of inviter and invitee
  // only: one arriving in a group chat is shown as the text it also is,
  // never offered.
  if( payload.invitation().isValid() && group_id == sender_user_id )
  {
    // **Acknowledged, not saved**: the inviter's outbox lets it go and his
    // record expires as for any unanswered invitation; nothing reaches the
    // chat, the notification or the console's groupInvitationReceived.
    if( m_dropGroupInvitationsFromNonContacts && effectiveRelationship( sender_user_id ) != User::Contact )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "dropping an invitation to group" << qPrintable( LogText::quoted( payload.invitation().groupName ) )
                         << "from user id" << sender_user_id << "-- not a Contact (Privacy/DropGroupInvitationsFromNonContacts)";
      m_networkStats.noteGroupInvitationDropped();
      postDeliveryReceipt( sender_user_id, payload.messageUuid() );
      return;
    }
    // **Its life, not its end**: expiresAt is the inviter's clock, and
    // judged by ours an invitation from a clock hours behind arrived
    // expired, one from a clock ahead lived as long as it said. The life
    // left is read on the inviter's own two stamps (expiresAt minus the
    // message's transmission time), where any skew cancels, bounded by
    // invitationExpirySecs (a missing end gets that), and counted from
    // our arrival on our clock.
    GroupInvitation invitation = payload.invitation();
    invitation.expiresAt = invitationExpiryHere( invitation.expiresAt, message.transmissionTime().isValid() ? message.transmissionTime() : payload.timestamp() );
    chat_message.setInvitation( invitation );
  }
  // So does an answer to one: acted on only there, and only from a
  // proven sender -- a direct link or an E2E envelope. One in a
  // plaintext envelope, whose origin is only its claim, is not taken at
  // all, never acknowledged: its sender keeps it queued and retries once
  // an E2E path exists (saved empty and acknowledged, it would be lost
  // for both sides).
  if( payload.invitationAnswer().isValid() && group_id == sender_user_id )
  {
    if( m_deliveringPlaintextRelay )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "not taking an invitation answer from user id" << sender_user_id << "through a plaintext relay envelope";
      return;
    }
    chat_message.setInvitationAnswer( payload.invitationAnswer() );
  }
  // A plugin session invitation and its answer: the same rules as the
  // group's -- the private chat with the sender only, the answer never from a
  // plaintext relay envelope.
  if( payload.pluginInvitation().isValid() && group_id == sender_user_id )
  {
    // The rc switch's silence: acknowledged and answered unavailable by
    // the host, never saved, counted or shown -- the group invitation of a
    // non-Contact above is dropped the same way.
    if( mp_pluginHost->isInvitationSuppressed( payload.pluginInvitation() ) )
    {
      mp_pluginHost->answerSuppressedInvitation( sender_user_id, payload.pluginInvitation() );
      postDeliveryReceipt( sender_user_id, payload.messageUuid() );
      return;
    }
    chat_message.setPluginInvitation( payload.pluginInvitation() );
  }
  if( payload.pluginInvitationAnswer().isValid() && group_id == sender_user_id )
  {
    if( m_deliveringPlaintextRelay )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "not taking a plugin invitation answer from user id" << sender_user_id << "through a plaintext relay envelope";
      return;
    }
    chat_message.setPluginInvitationAnswer( payload.pluginInvitationAnswer() );
  }
  // A missed attempt: the invitation's rule too (the private chat with its
  // sender only). Acknowledged and never saved -- its sender learns nothing
  // it would not of anyone away -- when the rc policy would silence it,
  // when its uuid is not the one its session derives (one row per
  // attempt), when this host knows the session already (the invitation
  // came: it rings, or rang, here, and this host writes its own line), or
  // when the session's row is taken already.
  // **A non-contact's is notified once per window**, whatever the mode it
  // names: the others are stored read, as the calls that do arrive.
  bool is_quiet_attempt = false;
  if( payload.pluginMissedAttempt().isValid() && group_id == sender_user_id )
  {
    const QUuid session_id = payload.pluginMissedAttempt().sessionId;
    if( mp_pluginHost->isMissedAttemptSuppressed( payload.pluginMissedAttempt() ) || payload.messageUuid() != PluginMissedAttempt::messageUuidFor( session_id, m_userManager.localUser().privateUuid() )
        || mp_pluginHost->session( session_id ).isValid() || !mp_pluginHost->claimMissedAttempt( session_id ) )
    {
      postDeliveryReceipt( sender_user_id, payload.messageUuid() );
      return;
    }
    chat_message.setPluginMissedAttempt( payload.pluginMissedAttempt() );
    is_quiet_attempt = effectiveRelationship( sender_user_id ) != User::Contact && !mp_pluginHost->takeNonContactNotice( m_userManager.findUser( sender_user_id ).privateUuid() );
  }

  // A poll in a group or a private chat; never in the room, where it stays
  // the question it also is.
  if( payload.poll().isValid() && group_id != ID_DEFAULT_CHAT )
    chat_message.setPoll( receivedPoll( payload.poll() ) );

  // **A copy retried after its deletion carries the placeholder only**: a
  // receiver that never had the message stores it deleted -- never unread,
  // never notified (onChatMessageSaved()).
  if( payload.deletedAt().isValid() )
  {
    chat_message.markDeletedForEveryone( payload.deletedAt() );
    chat_message.setChangeShownAt( m_chatMessagePlacement.placeChange( m_clockGuard.now(), message.transmissionTime(), payload.deletedAt(), chat_message.timestamp() ) );
  }

  // **A ring's own rows are stored Read**: its invitation and an answer to
  // it fold into the call's one row, so they are never unread -- the
  // missed attempt alone counts. Read here, before the save, so the stored
  // count says the same after a restart; no read receipt goes back.
  if( is_quiet_attempt || mp_pluginHost->isReadOnArrival( chat_message ) )
  {
    chat_message.addRecipient( ID_LOCAL_USER );
    chat_message.updateRecipientState( ID_LOCAL_USER, ReceiptState::Read, receiptArrivalTime( chat_message ) );
  }

  // What the room does not take -- a code, a file, a voice message, a text
  // over its bytes; in practice a BeeBEEP 5's, whose chat with everyone takes
  // them -- is kept whole in the sender's private chat, a preview of it here.
  if( group_id == ID_DEFAULT_CHAT && !chat_message.isDeleted() )
  {
    if( const std::optional<DefaultChatPreview::Kind> kind = SmartDefaultChatPlacement::kindNotTaken( chat_message ) )
    {
      keepOutsideTheRoom( chat_message, *kind );
      return;
    }
  }

  if( chat_message.groupId() == ID_DEFAULT_CHAT && chat_message.isReply() )
  {
    // Saved and acknowledged once the quoted message is looked up: one
    // database round trip, only for a reply.
    emit quotedMessageLookupRequested( chat_message );
    return;
  }

  acceptReceivedChatMessage( chat_message );
}

void Core::onQuotedMessageLookupCompleted( const ChatMessage& reply, const QList<ChatMessage>& messages )
{
  ChatMessage chat_message = reply;
  const auto quoted_it = std::ranges::find_if( messages, [ &reply ]( const ChatMessage& candidate )
  {
    return candidate.messageUuid() == reply.replyToMessageUuid();
  } );

  // **Only a message of the room itself**: a uuid naming one of our
  // private or group messages must not pull its text into a public room.
  if( quoted_it != messages.cend() && quoted_it->groupId() == ID_DEFAULT_CHAT )
  {
    // The whole text, not an excerpt: the original is a room message
    // too, within the room's bytes, and the bubble cuts what it shows.
    chat_message.setReplyToSenderId( quoted_it->senderId() );
    chat_message.setReplyToTextExcerpt( quoted_it->text() );
    ChatMessageAttachment quoted_attachment; // only the snapshot fields a quote shows -- see ChatMessage::replyToAttachment()
    quoted_attachment.fileName = quoted_it->attachment().fileName;
    quoted_attachment.isVoiceMessage = quoted_it->attachment().isVoiceMessage;
    quoted_attachment.durationMs = quoted_it->attachment().durationMs;
    chat_message.setReplyToAttachment( quoted_attachment );
  }
  else
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "message" << qPrintable( reply.messageUuid().toString( QUuid::WithoutBraces ) )
                       << "quotes a message of the room we do not hold -- kept as the uuid alone";
  }

  acceptReceivedChatMessage( chat_message );
}

void Core::acceptReceivedChatMessage( const ChatMessage& chat_message )
{
  qCDebug( lcCore ) << qPrintable( objectName() ) << "received chat message" << qPrintable( chat_message.messageUuid().toString( QUuid::WithoutBraces ) ) << "from user id" << chat_message.senderId()
                     << "for chat id" << chat_message.groupId() << "-- awaiting persistence before acknowledging";

  // The same rule as onChatMessageSaved()'s, for a copy still waiting for
  // its save: another sender's message under its uuid would replace it here
  // and be acknowledged with the first one's outcome.
  const ChatMessage waiting = m_inbox.pending( chat_message.messageUuid() );
  if( waiting.isValid() && ( waiting.senderId() != chat_message.senderId() || waiting.groupId() != chat_message.groupId() ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing chat message" << qPrintable( chat_message.messageUuid().toString( QUuid::WithoutBraces ) ) << "from user id" << chat_message.senderId()
                         << "for chat id" << chat_message.groupId() << "-- its uuid names a message of user id" << waiting.senderId() << "in chat id" << waiting.groupId() << "still being saved; not acknowledged";
    m_networkStats.noteChatMessageUuidTaken();
    return;
  }

  m_inbox.trackPending( chat_message );
  emit chatMessageSaveRequested( chat_message, true ); // insert-if-absent: a sender's retry must never overwrite what this installation already holds, see the signal's own doc comment
}

void Core::keepOutsideTheRoom( const ChatMessage& chat_message, DefaultChatPreview::Kind kind )
{
  const VNumber sender_id = chat_message.senderId();
  const VNumber private_chat_id = resolveIncomingChatId( sender_id, QUuid() ); // the private chat with the sender, materialized if new
  if( private_chat_id == ID_INVALID )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "cannot keep a message for the room from user id" << sender_id << "in a private chat -- discarding it";
    return;
  }

  ChatMessage whole = chat_message;
  whole.setGroupId( private_chat_id );
  whole.setSentToEveryone( true );
  // A reply in the room names the quoted message alone, which this chat does not hold.
  whole.setReplyToMessageUuid( QUuid() );
  whole.addRecipient( ID_LOCAL_USER );
  whole.updateRecipientState( ID_LOCAL_USER, ReceiptState::Read, receiptArrivalTime( whole ) );

  const ChatMessage preview = SmartDefaultChatPlacement::previewOf( whole, kind );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "keeping a" << qPrintable( DefaultChatPreview::kindName( kind ) ) << "sent to the room by user id" << sender_id
                     << "in their private chat, its preview" << qPrintable( preview.messageUuid().toString( QUuid::WithoutBraces ) ) << "in the room";

  // The preview: written here, as a missed attempt written here is -- persisted, then shown, counted and notified, never acknowledged.
  m_writtenHereMessageUuids.insert( preview.messageUuid() );
  m_inbox.trackPending( preview );
  emit chatMessageSaveRequested( preview, true );

  acceptReceivedChatMessage( whole );
}

QList<ChatMention> Core::scanMentions( VNumber chat_id, const QString& text, const QList<QUuid>& hints ) const
{
  const Group group = m_groupManager.findGroup( chat_id );
  if( !group.isValid() || group.groupType() != Group::CustomGroup || !text.contains( QLatin1Char( '@' ) ) )
    return {};

  QList<ChatMentionScanner::Member> members;
  for( const VNumber member_id : group.usersId() )
  {
    const User member = m_userManager.findUser( member_id );
    if( member.isValid() )
      members.append( ChatMentionScanner::Member{ member.privateUuid(), member.profile().displayName() } );
  }
  return ChatMentionScanner::scan( text, members, hints, m_userManager.localUser().privateUuid() );
}

void Core::takeReceivedMentions( ChatMessage& chat_message, const QList<ChatMention>& mentions )
{
  const Group group = m_groupManager.findGroup( chat_message.groupId() );
  if( !group.isValid() || group.groupType() != Group::CustomGroup || chat_message.senderId() == ID_LOCAL_USER )
    return;

  const QUuid local_uuid = m_userManager.localUser().privateUuid();
  QList<ChatMention> kept;
  bool mentions_me = chat_message.isReply() && chat_message.replyToSenderId() == ID_LOCAL_USER;
  for( const ChatMention& mention : mentions )
  {
    // A uuid nobody here knows has no name to show and no one to call.
    if( !mention.isEveryone() && !m_userManager.findUserByUuid( mention.userUuid ).isValid() )
      continue;
    kept.append( mention );
    if( mention.isEveryone() || mention.userUuid == local_uuid )
      mentions_me = true;
  }

  chat_message.setMentions( kept );
  chat_message.setMentionsMe( mentions_me );
}

void Core::countUnread( const ChatMessage& chat_message )
{
  const VNumber chat_id = chat_message.groupId();
  if( chat_message.mentionsMe() )
    emit unreadMentionCountChanged( chat_id, ++m_unreadMentionCounts[ chat_id ] );

  const int new_unread_count = ++m_unreadCounts[ chat_id ];
  emit unreadCountChanged( chat_id, new_unread_count );
}

void Core::rejectStrayGroupMessage( VNumber sender_user_id, const Group& group )
{
  if( !group.hasUser( ID_LOCAL_USER ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "silently discarding a stray ChatMessage for group id" << group.id()
                       << "from non-member user id" << sender_user_id << "-- we are not a current member of it either";
    return;
  }

  // **Once a minute per peer and group, and never our snapshot**: each
  // stray message used to cost a stored reply and the members, their keys
  // and cards, to someone who is not a member. An admin tells it, signed;
  // nobody else can say anything that can be checked.
  if( !takeGroupAnswerTurn( sender_user_id, group.id() ) )
    return;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "rejecting a ChatMessage for group id" << group.id() << "from user id" << sender_user_id
                     << "-- not a current member; replying, and telling it if we are an admin";

  sendAutoResponseChatMessage( group.id(), group.privateUuid(), sender_user_id,
    tr( "You are no longer a member of this group; your message was not delivered." ) );
  static_cast<void>( tellNotMember( sender_user_id, group ) );
}

void Core::sendAutoResponseChatMessage( VNumber chat_id, const QUuid& group_uuid, VNumber recipient_id, const QString& text )
{
  ChatMessage reply;
  reply.setMessageUuid( QUuid::createUuid() );
  reply.setGroupId( chat_id );
  reply.setSenderId( ID_LOCAL_USER );
  reply.setText( text );
  reply.setTimestamp( m_chatMessagePlacement.placeWritten( chat_id, m_clockGuard.now() ) );
  reply.setAutoResponse( true );
  reply.addRecipient( recipient_id );

  const ChatMessagePayload reply_payload( reply.messageUuid(), text, group_uuid, reply.timestamp(), true );
  post( recipient_id, Message( Message::Type::ChatMessage, reply_payload.toByteArray() ), SmartOutbox::Kind::Fresh );
  m_pendingDeliveryAcks.insert( reply.messageUuid(), reply );

  m_lastMessageByChatId[ chat_id ] = reply;
  emit chatMessageAdded( reply );
}

QUuid Core::resolveOutgoingChatUuid( VNumber chat_id ) const
{
  if( chat_id == ID_DEFAULT_CHAT )
    return m_groupManager.defaultGroup().privateUuid();

  const Group group = m_groupManager.findGroup( chat_id );
  if( group.isValid() && group.groupType() == Group::CustomGroup )
    return group.privateUuid();

  return QUuid(); // a private 1-to-1 chat has no id of its own on the wire
}

QUuid Core::quotedSenderUuid( VNumber sender_id, const QUuid& sender_uuid ) const
{
  return sender_id != ID_INVALID ? m_userManager.findUser( sender_id ).privateUuid() : sender_uuid;
}

VNumber Core::resolveIncomingChatId( VNumber sender_user_id, const QUuid& group_uuid )
{
  if( group_uuid.isNull() )
  {
    m_groupManager.privateGroupForUser( sender_user_id ); // ensure it exists on the receiving side too
    return sender_user_id;
  }

  const Group group = m_groupManager.findGroupByUuid( group_uuid );
  if( !group.isValid() )
    return ID_INVALID;

  if( group.groupType() == Group::CustomGroup && !group.hasUser( ID_LOCAL_USER ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "dropping a message from user id" << sender_user_id << "for group id" << group.id()
                       << "-- the local user is no longer a member of it";
    return ID_INVALID;
  }

  return group.id();
}

void Core::acknowledgeRedelivery( const ChatMessage& chat_message )
{
  if( chat_message.groupId() == ID_DEFAULT_CHAT )
    m_defaultChatPace.refund( chat_message.senderId() ); // charged on arrival, but not a new message
  else if( chat_message.groupId() == chat_message.senderId() )
    m_strangerChatPace.refund( chat_message.senderId() ); // the same for a non-contact's private chat; nothing kept for a contact

  if( chat_message.isWrittenHere() || isMeshBeep( chat_message ) )
    return; // never sent, or a beep over the mesh: nobody waits for its ack

  postDeliveryReceipt( chat_message.senderId(), chat_message.messageUuid() );
  if( chat_message.isOverMesh() && chat_message.compactId().has_value() )
    m_compactAckQueue.add( m_userManager.findUser( chat_message.senderId() ).privateUuid(), *chat_message.compactId(), m_monotonicClock.elapsed() );
}

void Core::onChatMessageSaved( const QUuid& message_uuid, ChatMessageSaveOutcome outcome )
{
  // What this save pushed out of the low-disk hold: an incoming one is no longer tracked here (its sender sends it
  // again, and that resend is taken anew); one of the user's own is lost, which the low-disk banner says.
  for( const QUuid& evicted : std::as_const( outcome.evictedFromHold ) )
  {
    if( m_inbox.take( evicted ).isValid() )
      qCDebug( lcCore ) << qPrintable( objectName() ) << "chat message" << qPrintable( evicted.toString( QUuid::WithoutBraces ) )
                         << "left the low-disk hold -- its sender sends it again";
  }
  if( outcome.ownEvictedFromHold && !m_lowDiskOwnMessagesLost )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "the low-disk hold is past its bound for the user's own messages -- the oldest not yet saved are lost";
    m_lowDiskOwnMessagesLost = true;
    emit lowDiskSpaceChanged();
  }

  ChatMessage chat_message = m_inbox.take( message_uuid );
  if( !chat_message.isValid() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring a persistence outcome for an untracked or already-resolved chat message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) );
    return;
  }

  // The unread count must only ever be bumped once per message, at its
  // very first surfacing -- not the ID_LOCAL_USER promotion added
  // above (which is empty by default). A message re-entering here after
  // having been shown once already as temporary (isTemporary() still
  // true on the tracked copy) must not be counted a second time.
  const bool is_first_time = !chat_message.isTemporary();

  if( outcome.deferred )
  {
    // Still not durable: keep tracking it (a later flush needs to find it
    // again), show it to the local user marked "not saved", but withhold
    // the ack -- exactly the same "never acknowledge something not
    // actually durable" rule the genuine-failure branch below already
    // follows, just not a permanent dead end this time. addRecipient()
    // defaults to Pending, correctly still "unread" -- see this method's
    // own regression note on why marking a still-temporary message Read
    // must survive a later, successful flush.
    chat_message.addRecipient( ID_LOCAL_USER );
    chat_message.setTemporary( true );

    qCDebug( lcCore ) << qPrintable( objectName() ) << "chat message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) ) << "deferred (low disk space) -- showing it, not yet acknowledging";

    m_inbox.trackPending( chat_message );
    m_chatIdsWithMessages.insert( chat_message.groupId() );
    m_lastMessageByChatId[ chat_message.groupId() ] = chat_message;
    emit chatMessageAdded( chat_message );

    if( is_first_time && !chat_message.isDeleted() && chat_message.recipientState( ID_LOCAL_USER ) != ReceiptState::Read )
      countUnread( chat_message );
    return;
  }

  if( outcome.deletedHere )
  {
    // Its receipt never reached the sender, and the user deleted it
    // meanwhile: only the receipt goes out again. Nothing is shown,
    // counted, offered or announced.
    qCDebug( lcCore ) << qPrintable( objectName() ) << "chat message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) ) << "was deleted here -- a re-delivery, acknowledging again and nothing else";
    acknowledgeRedelivery( chat_message );
    return;
  }

  if( outcome.assignedId == ID_INVALID )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "failed to save chat message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) ) << "from user id" << chat_message.senderId()
                         << "-- not acknowledging it";
    return;
  }

  // **A uuid is the first holder's only when the row is the same sender's
  // in the same chat**: another sender's message under it is refused, never
  // acknowledged -- otherwise whoever lands a uuid first would have the
  // real message taken for a copy and its sender told Delivered.
  if( outcome.alreadyExisted && ( outcome.existingSenderId != chat_message.senderId() || outcome.existingGroupId != chat_message.groupId() ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing chat message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) ) << "from user id" << chat_message.senderId()
                         << "for chat id" << chat_message.groupId() << "-- its uuid names a row of user id" << outcome.existingSenderId << "in chat id" << outcome.existingGroupId << "; not acknowledged";
    m_networkStats.noteChatMessageUuidTaken();
    return;
  }

  if( outcome.alreadyExisted )
  {
    // A sender's retry of a message this installation already holds: the
    // stored row was left untouched, the local user already saw it and
    // it was already counted as unread, so nothing surfaces again --
    // only the DeliveryAck the sender is evidently still waiting for
    // goes out once more.
    qCDebug( lcCore ) << qPrintable( objectName() ) << "chat message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) ) << "was already stored as id" << outcome.assignedId << "-- a re-delivery, acknowledging again without touching the local copy";

    acknowledgeRedelivery( chat_message );
    return;
  }

  chat_message.setId( outcome.assignedId );
  chat_message.setTemporary( false );

  // A received ChatMessage is, by definition, durably Delivered to this
  // local user the instant persistence is confirmed -- ID_LOCAL_USER is
  // the sole receipt entry for a received copy (distinct from
  // m_pendingDeliveryAcks, which is the SENDER's own bookkeeping of what
  // *we* sent; see that member's own comment). Guarded against regressing
  // an already-Read state: a still-temporary message can be opened and
  // marked Read by the local user before a later flush lands here.
  chat_message.addRecipient( ID_LOCAL_USER );
  if( chat_message.recipientState( ID_LOCAL_USER ) != ReceiptState::Read )
    chat_message.updateRecipientState( ID_LOCAL_USER, chat_message.isDeleted() ? ReceiptState::Read : ReceiptState::Delivered, receiptArrivalTime( chat_message ) );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "chat message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) ) << "saved with id" << outcome.assignedId
                     << ( chat_message.isWrittenHere() ? "-- written here, nothing to acknowledge" : "-- acknowledging" );

  m_chatIdsWithMessages.insert( chat_message.groupId() );
  m_lastMessageByChatId[ chat_message.groupId() ] = chat_message;
  noteInHistory( chat_message.senderId() ); // their message names them: never erased from now on
  emit chatMessageAdded( chat_message );
  // Once durable, never on the deferred path above (this branch runs once
  // per message: a re-delivery returned earlier), and never for one already
  // void by our clock -- the message stays in the chat, not offered.
  if( chat_message.isInvitation() && ( !chat_message.invitation().expiresAt.isValid() || chat_message.invitation().expiresAt > m_clockGuard.now() ) )
    emit groupInvitationReceived( chat_message );

  if( chat_message.hasAttachment() )
    processIncomingAttachment( chat_message );

  // A row written here in the sender's name was never sent, a beep over the mesh is acknowledged by nobody: no ack.
  if( !chat_message.isWrittenHere() && !isMeshBeep( chat_message ) )
  {
    postDeliveryReceipt( chat_message.senderId(), chat_message.messageUuid() ); // the sender's checkmark: a tick of delay is a tick of doubt
    // **Deliberately both acks** for a text that came over the mesh: the
    // Message link's waits for a link, the mesh's leaves within the ack
    // delay; the sender counts whichever comes first, once.
    if( chat_message.isOverMesh() && chat_message.compactId().has_value() )
      m_compactAckQueue.add( m_userManager.findUser( chat_message.senderId() ).privateUuid(), *chat_message.compactId(), m_monotonicClock.elapsed() );
  }

  // Once durable, once per message, as the invitation -- and after the
  // ack: that Fresh ack drains the sender's whole queue at once, and an
  // acceptance completed before it would hand the new member the group
  // a tick before the others get her card, so her first message to them
  // could not be decrypted until its 30-tick retry. Completed after it,
  // her snapshot and theirs leave on the same tick.
  if( chat_message.isInvitationAnswer() )
    processGroupInvitationAnswer( chat_message );

  // A Contact's invitation, accepted by itself when the user said so:
  // once durable and offered (expired ones were not), after the ack, with
  // the same signed acceptance a tap sends. Refused like a tap would be
  // (already a member, no signing identity): then it stays a question.
  // From a Contact whose key change the person has not confirmed it stays
  // a question too: nothing is accepted on that key's word alone.
  if( chat_message.isInvitation() && m_acceptGroupInvitationsFromContacts
      && ( !chat_message.invitation().expiresAt.isValid() || chat_message.invitation().expiresAt > m_clockGuard.now() )
      && effectiveRelationship( chat_message.senderId() ) == User::Contact
      && !m_userManager.findUser( chat_message.senderId() ).isE2eKeyChangeUnconfirmed() )
    static_cast<void>( answerGroupInvitation( chat_message.senderId(), chat_message.invitation(), true, true ) );

  // The plugin session's invitation and answer, once durable and after the ack, as the group's.
  if( chat_message.isPluginInvitation() )
    mp_pluginHost->onInvitationReceived( chat_message.senderId(), chat_message );
  if( chat_message.isPluginInvitationAnswer() )
    mp_pluginHost->onInvitationAnswerReceived( chat_message.senderId(), chat_message );

  if( is_first_time && !chat_message.isDeleted() && chat_message.recipientState( ID_LOCAL_USER ) != ReceiptState::Read ) // read on arrival: a ring's own rows
    countUnread( chat_message );
}

void Core::onDeferredChatMessageFlushed( const ChatMessage& flushed_message )
{
  // Stop tracking whatever stale copy m_inbox still holds, if any -- see
  // this method's own doc comment on why flushed_message itself, not
  // m_inbox, is the authoritative state from here on. The taken copy
  // itself is deliberately discarded, not read from.
  [[maybe_unused]] const ChatMessage stale_copy = m_inbox.take( flushed_message.messageUuid() );

  ChatMessage chat_message = flushed_message;
  chat_message.setTemporary( false );

  // Mirrors onChatMessagePersistenceDeferred()'s own sync in the other
  // direction -- m_pendingDeliveryAcks' resident copy (locally-sent
  // messages only) must not keep reporting isTemporary(true) once this
  // flush actually landed, or the next ack-driven re-emission from that
  // map would resurrect the "not saved" badge on an already-durable message.
  {
    auto it = m_pendingDeliveryAcks.find( chat_message.messageUuid() );
    if( it != m_pendingDeliveryAcks.end() )
      it.value().setTemporary( false );
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "chat message" << qPrintable( chat_message.messageUuid().toString( QUuid::WithoutBraces ) ) << "saved with id" << chat_message.id()
                     << "after being held in memory";

  emit chatMessageAdded( chat_message );

  // A locally-SENT message (Core::sendChatMessage()'s own fire-and-forget
  // chatMessageAdded -> saveChatMessage() path) can already end up
  // deferred and flushed through this exact same method -- senderId() is
  // ID_LOCAL_USER in that case, and there is no sender to acknowledge to:
  // OutboxMessageManager::enqueue() has no guard of its own against
  // ID_LOCAL_USER, and Core::onTickEvent()'s drain loop would then skip
  // that entry forever (the local user's own status() never becomes
  // Online), leaking it permanently. A real bug found and fixed the same
  // day this method was written -- verified missing by every existing
  // test, since none of them exercised a flushed *outgoing* message.
  if( chat_message.senderId() == ID_LOCAL_USER )
    return;

  qCDebug( lcCore ) << qPrintable( objectName() ) << "acknowledging chat message" << qPrintable( chat_message.messageUuid().toString( QUuid::WithoutBraces ) );

  // A row written here in the sender's name was never sent, a beep over the mesh is acknowledged by nobody: no ack.
  if( !chat_message.isWrittenHere() && !isMeshBeep( chat_message ) )
  {
    postDeliveryReceipt( chat_message.senderId(), chat_message.messageUuid() ); // the sender's checkmark: a tick of delay is a tick of doubt
    // **Deliberately both acks** for a text that came over the mesh: the
    // Message link's waits for a link, the mesh's leaves within the ack
    // delay; the sender counts whichever comes first, once.
    if( chat_message.isOverMesh() && chat_message.compactId().has_value() )
      m_compactAckQueue.add( m_userManager.findUser( chat_message.senderId() ).privateUuid(), *chat_message.compactId(), m_monotonicClock.elapsed() );
  }

  // An answer held through low disk space is acted on once durable, here,
  // after its ack, as onChatMessageSaved() does.
  if( chat_message.isInvitationAnswer() )
    processGroupInvitationAnswer( chat_message );
  if( chat_message.isPluginInvitation() )
    mp_pluginHost->onInvitationReceived( chat_message.senderId(), chat_message );
  if( chat_message.isPluginInvitationAnswer() )
    mp_pluginHost->onInvitationAnswerReceived( chat_message.senderId(), chat_message );
}

void Core::onChatMessagePersistenceDeferred( const ChatMessage& message )
{
  if( message.isTemporary() )
    return; // the re-entrant echo of this method's own emit below, already marked -- stop here, see this method's own doc comment

  ChatMessage temporary_copy = message;
  temporary_copy.setTemporary( true );

  // Keep m_pendingDeliveryAcks' own resident copy in sync -- see this
  // method's own doc comment on why, and onDeferredChatMessageFlushed()
  // for the mirror sync back to isTemporary(false).
  auto it = m_pendingDeliveryAcks.find( temporary_copy.messageUuid() );
  if( it != m_pendingDeliveryAcks.end() )
    it.value().setTemporary( true );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "chat message" << qPrintable( temporary_copy.messageUuid().toString( QUuid::WithoutBraces ) ) << "deferred (low disk space)";

  emit chatMessageAdded( temporary_copy );
}

void Core::onChatMessagesMarkedRead( VNumber chat_id, const QList<ChatMessageReadMark>& marks, const QDateTime& at )
{
  if( marks.isEmpty() )
    return; // nothing was actually unread -- avoid a spurious unreadCountChanged(chat_id, 0)

  QList<QUuid> read_uuids;
  QSet<VNumber> senders;
  for( const ChatMessageReadMark& mark : marks )
  {
    read_uuids.append( mark.messageUuid );
    if( !mark.writtenHere ) // a row this device wrote in another's name: its sender never sent it, and is told nothing of it
      senders.insert( mark.senderId );
    markLastMessageRead( chat_id, mark.messageUuid, at );
  }

  // **The room sends no read receipt**: what is read there is this
  // installation's own business (the unread count below), never its
  // writers'.
  if( chat_id == ID_DEFAULT_CHAT )
    senders.clear();

  // Empty message list -- "every currently-unread message in this chat is
  // Read", ChatMessageReadPayload's own "mark all" convention. No
  // per-sender cutoff to compute -- just who needs telling.
  const QUuid chat_uuid = resolveOutgoingChatUuid( chat_id );
  for( VNumber sender_id : senders )
  {
    const ChatMessageReadPayload read_ack( chat_uuid, QList<QUuid>() );
    post( sender_id, Message( Message::Type::ChatMessageRead, read_ack.toByteArray() ), SmartOutbox::Kind::Backlog );
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "marked" << marks.size() << "message(s) read in chat id" << chat_id
                     << "-- acknowledging" << senders.size() << "sender(s)";

  m_unreadCounts.remove( chat_id ); // "mark whole chat read" means exactly 0 now, self-healing any prior drift
  const bool had_mentions = m_unreadMentionCounts.remove( chat_id );
  emit chatMessagesMarkedRead( chat_id, read_uuids, at );
  if( had_mentions )
    emit unreadMentionCountChanged( chat_id, 0 );
  emit unreadCountChanged( chat_id, 0 );
}

void Core::onMessageMarkedRead( VNumber chat_id, const QUuid& message_uuid, const QList<ChatMessageReadMark>& marks, const QDateTime& at )
{
  const auto mark_it = std::ranges::find_if( marks, [ &message_uuid ]( const ChatMessageReadMark& mark ) { return mark.messageUuid == message_uuid; } );
  if( mark_it == marks.cend() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "markMessageRead() changed nothing for message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) )
                       << "-- unknown, our own, or already read";
    return;
  }

  if( mark_it->groupId != chat_id )
    return; // wrong chat -- see this method's own doc comment

  const VNumber sender_id = mark_it->senderId;
  markLastMessageRead( chat_id, message_uuid, at );

  int new_unread_count = -1;
  const auto count_it = m_unreadCounts.find( chat_id );
  if( count_it != m_unreadCounts.end() )
  {
    new_unread_count = --count_it.value();
    if( new_unread_count <= 0 )
      m_unreadCounts.erase( count_it );
  }

  // The room sends no read receipt -- see onChatMessagesMarkedRead() -- and nor does a row this device wrote in another's name.
  if( chat_id != ID_DEFAULT_CHAT && !mark_it->writtenHere )
  {
    m_pendingReadAcks[ sender_id ][ chat_id ].append( message_uuid ); // a repeat is dropped at the flush, never searched for here
    m_pendingReadAckTicksSinceLastEvent[ sender_id ] = 0;

    qCDebug( lcCore ) << qPrintable( objectName() ) << "message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) ) << "marked read in chat id" << chat_id
                       << "-- queued for a batched ack to user id" << sender_id;
  }

  int new_mention_count = -1;
  const auto mention_it = mark_it->mentionsMe ? m_unreadMentionCounts.find( chat_id ) : m_unreadMentionCounts.end();
  if( mention_it != m_unreadMentionCounts.end() )
  {
    new_mention_count = --mention_it.value();
    if( new_mention_count <= 0 )
      m_unreadMentionCounts.erase( mention_it );
  }

  emit chatMessagesMarkedRead( chat_id, QList<QUuid>{ message_uuid }, at );
  if( new_mention_count >= 0 )
    emit unreadMentionCountChanged( chat_id, qMax( new_mention_count, 0 ) );
  if( new_unread_count >= 0 )
    emit unreadCountChanged( chat_id, qMax( new_unread_count, 0 ) );
}

void Core::markLastMessageRead( VNumber chat_id, const QUuid& message_uuid, const QDateTime& at )
{
  auto last_it = m_lastMessageByChatId.find( chat_id );
  if( last_it == m_lastMessageByChatId.end() || last_it.value().messageUuid() != message_uuid )
    return;

  ChatMessage& last_message = last_it.value();
  last_message.addRecipient( ID_LOCAL_USER );
  last_message.updateRecipientState( ID_LOCAL_USER, ReceiptState::Read, at );
}

void Core::onChatMessageReceiptReceived( VNumber sender_user_id, const Message& message )
{
  bool ok = false;
  const ChatMessageReceiptPayload payload = ChatMessageReceiptPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }

  for( const QUuid& message_uuid : payload.messageUuids() )
    (void)applyDeliveryAck( sender_user_id, message_uuid, true );
}

void Core::postDeliveryReceipt( VNumber recipient_id, const QUuid& message_uuid )
{
  auto due = m_deliveryReceiptsDue.find( recipient_id );
  if( due == m_deliveryReceiptsDue.end() )
  {
    due = m_deliveryReceiptsDue.insert( recipient_id, {} );
    m_deliveryReceiptRecipients.append( recipient_id );
  }
  due.value().append( message_uuid );

  if( m_deliveryReceiptFlushArmed )
    return;
  m_deliveryReceiptFlushArmed = true;
  // **Nothing waits**: the end of this turn of the event loop, never the
  // outbox's tick -- what shares the frame is what fell due together,
  // the saves of one burst of arrivals.
  QMetaObject::invokeMethod( this, ThreadHandOff::wrap( [ this ]() { flushDeliveryReceipts(); } ), Qt::QueuedConnection );
}

void Core::flushDeliveryReceipts()
{
  m_deliveryReceiptFlushArmed = false;
  const QList<VNumber> recipients = std::exchange( m_deliveryReceiptRecipients, {} );
  QHash<VNumber, QList<QUuid>> due = std::exchange( m_deliveryReceiptsDue, {} );

  for( VNumber recipient_id : recipients )
  {
    // A re-delivery acknowledged twice in one turn is one uuid.
    QList<QUuid> message_uuids;
    QSet<QUuid> seen;
    for( const QUuid& message_uuid : due.value( recipient_id ) )
    {
      if( !seen.contains( message_uuid ) )
      {
        seen.insert( message_uuid );
        message_uuids.append( message_uuid );
      }
    }
    for( qsizetype from = 0; from < message_uuids.size(); from += ChatMessageReceiptPayload::c_maxMessageUuids )
    {
      const ChatMessageReceiptPayload receipt( message_uuids.mid( from, ChatMessageReceiptPayload::c_maxMessageUuids ) );
      post( recipient_id, Message( Message::Type::ChatMessageReceipt, receipt.toByteArray() ), SmartOutbox::Kind::Fresh );
    }
  }
}

bool Core::applyDeliveryAck( VNumber recipient_id, const QUuid& message_uuid, bool over_message_link )
{
  auto it = m_pendingDeliveryAcks.find( message_uuid );
  if( it == m_pendingDeliveryAcks.end() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "discarding a delivery ack from user id" << recipient_id
                       << "for an untracked or already fully-acknowledged message" << message_uuid;
    return false;
  }

  ChatMessage& chat_message = it.value();
  if( !chat_message.recipients().contains( recipient_id ) )
  {
    // Changes nothing and announces nothing: only a recipient's ack is a receipt.
    qCDebug( lcCore ) << qPrintable( objectName() ) << "discarding a delivery ack from user id" << recipient_id << "-- not a recipient of message"
                       << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) );
    return false;
  }
  // **One Delivered, one receipt**: the same copy may be acknowledged twice
  // -- over a Message link and over the mesh, in either order, or a
  // re-delivery's second ack -- and only the first one is news.
  const ReceiptState current = chat_message.recipientState( recipient_id );
  if( current == ReceiptState::Delivered || current == ReceiptState::Read )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "chat message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) ) << "already delivered to user id" << recipient_id << "-- a second ack";
    return false;
  }

  // **Delivered by the mesh, the copy still queued for a link is
  // withdrawn**: it would travel whole only to be taken there for a copy.
  // Before the state changes, while the copy is still owed.
  if( !over_message_link )
    (void)stopOwingCopy( chat_message, recipient_id );

  // This machine's own arrival time, never the ack's own -- see receiptArrivalTime().
  chat_message.updateRecipientState( recipient_id, ReceiptState::Delivered, receiptArrivalTime( chat_message ) );

  // Relayed? The hop it went through just proved it can deliver to recipient_id.
  const VNumber relay_hop_id = m_pendingDeliveryAckRelayHops.value( message_uuid ).value( recipient_id, ID_INVALID );
  if( relay_hop_id != ID_INVALID && over_message_link )
    m_relayRoutingTable.recordDeliverySucceeded( m_userManager.findUser( recipient_id ).privateUuid(), relay_hop_id );
  if( relay_hop_id != ID_INVALID )
    m_pendingDeliveryAckRelayHops[ message_uuid ].remove( recipient_id );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "chat message" << qPrintable( chat_message.messageUuid().toString( QUuid::WithoutBraces ) ) << "delivered to user id" << recipient_id;

  const ChatMessage delivered_copy = chat_message; // announced last, after the bookkeeping below

  // The room asks for no read receipt: its message is done once every
  // copy is Delivered or Failed, never "once every recipient read it".
  if( !isCopyStillOwed( chat_message ) )
  {
    m_pendingDeliveryAcks.erase( it );
    m_pendingDeliveryAckTicksSinceAttempt.remove( message_uuid );
    m_pendingDeliveryAckRelayHops.remove( message_uuid );
    m_defaultChatCopySentAt.remove( message_uuid );
  }

  announceReceipt( delivered_copy, recipient_id );
  releaseHeldChange( message_uuid, recipient_id ); // the message is stored there: its change may follow
  return true;
}

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
void Core::markLegacyAttachmentDelivered( const QUuid& message_id, VNumber peer_id )
{
  auto it = m_pendingDeliveryAcks.find( message_id );
  if( it == m_pendingDeliveryAcks.end() )
    return; // a text+attachment message was already delivered by its BEE-CHAT ack

  ChatMessage& chat_message = it.value();
  const ReceiptState current = chat_message.recipientState( peer_id );
  if( current == ReceiptState::Delivered || current == ReceiptState::Read )
    return;

  chat_message.updateRecipientState( peer_id, ReceiptState::Delivered, receiptArrivalTime( chat_message ) );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "legacy attachment message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) )
                     << "marked delivered to user id" << peer_id << "on file-transfer completion";
  const ChatMessage delivered_copy = chat_message;

  if( !isCopyStillOwed( chat_message ) )
  {
    m_pendingDeliveryAcks.erase( it );
    m_pendingDeliveryAckTicksSinceAttempt.remove( message_id );
    m_pendingDeliveryAckRelayHops.remove( message_id );
  }

  announceReceipt( delivered_copy, peer_id );
}
#endif

void Core::onChatMessageReadReceived( VNumber sender_user_id, const Message& message )
{
  bool ok = false;
  const ChatMessageReadPayload payload = ChatMessageReadPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }

  const VNumber chat_id = resolveIncomingChatId( sender_user_id, payload.chatUuid() );
  if( chat_id == ID_INVALID )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "discarding a ChatMessageRead message for an unknown group from user id" << sender_user_id;
    return;
  }

  // The room asks for no read receipt, so one arriving -- from an older
  // build, or a 5.x BEE-READ the bridge turned into one -- changes nothing.
  if( chat_id == ID_DEFAULT_CHAT )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring a read receipt for the room of whoever is online now from user id" << sender_user_id;
    return;
  }

  // Best-effort: one dropped over a non-contact's pace is asked again by the next link's read request.
  if( isOverStrangerPace( sender_user_id, chat_id, SmartStrangerChatPace::Kind::BestEffort ) )
    return;

  const bool mark_entire_chat = payload.messageUuids().isEmpty(); // "mark all" convention, ChatMessageReadPayload's own class comment
  // A set: every pending message is looked up in up to 4,096 named ones.
  const QSet<QUuid> named( payload.messageUuids().cbegin(), payload.messageUuids().cend() );

  // A copy still in flight in memory (its Sent recipient read it before
  // the delivery ack came) settles here, so the ack retry stops resending
  // it -- announced by nobody here: the database is the one place a Read
  // is applied and announced (onMessagesReadBy()).
  QList<QUuid> to_prune;
  QList<QUuid> released; // read there, so stored there: a change held for them may follow
  for( auto it = m_pendingDeliveryAcks.begin(); it != m_pendingDeliveryAcks.end(); ++it )
  {
    ChatMessage& chat_message = it.value();
    if( chat_message.senderId() != ID_LOCAL_USER || chat_message.groupId() != chat_id )
      continue;
    if( !mark_entire_chat && !named.contains( chat_message.messageUuid() ) )
      continue; // not named by this ack
    const ReceiptState state = chat_message.recipientState( sender_user_id );
    if( state != ReceiptState::Pending && state != ReceiptState::Sent )
      continue;

    chat_message.updateRecipientState( sender_user_id, ReceiptState::Read, receiptArrivalTime( chat_message ) );
    released.append( it.key() );
    if( !isCopyStillOwed( chat_message ) )
      to_prune.append( it.key() );
  }

  for( const QUuid& uuid : to_prune )
  {
    m_pendingDeliveryAcks.remove( uuid );
    m_pendingDeliveryAckTicksSinceAttempt.remove( uuid );
    m_pendingDeliveryAckRelayHops.remove( uuid );
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "a read ack from user id" << sender_user_id << "for chat id" << chat_id
                     << "naming" << ( mark_entire_chat ? QStringLiteral( "every message" ) : QString::number( payload.messageUuids().size() ) )
                     << "-- settled" << to_prune.size() << "in memory, applied by the database";
  emit readAcknowledgmentReceived( chat_id, sender_user_id, payload.messageUuids(), m_clockGuard.nowUtc() );
  for( const QUuid& uuid : std::as_const( released ) )
    releaseHeldChange( uuid, sender_user_id );
}

void Core::onMessagesReadBy( VNumber chat_id, VNumber recipient_id, const QList<ChatMessageReceiptUpdate>& updates, const QDateTime& at )
{
  for( const ChatMessageReceiptUpdate& update : updates )
  {
    auto last_it = m_lastMessageByChatId.find( chat_id );
    if( last_it != m_lastMessageByChatId.end() && last_it.value().messageUuid() == update.messageUuid )
      last_it.value().updateRecipientState( recipient_id, ReceiptState::Read, at );
  }

  for( const ChatMessageReceiptUpdate& update : updates )
    emit chatMessageReceiptChanged( chat_id, update.messageUuid, recipient_id, ReceiptState::Read, at, ChatMessageReceiptReason::None, update.summary );
}

void Core::onWaitingCopiesExpired( const QList<ChatMessageReceiptUpdate>& expired )
{
  if( expired.isEmpty() )
    return;

  const QDateTime now = m_clockGuard.nowUtc();
  QList<const ChatMessageReceiptUpdate*> to_announce; // announced after the loop -- see failLateDefaultChatCopies()
  for( const ChatMessageReceiptUpdate& update : expired )
  {
    auto message_it = m_pendingDeliveryAcks.find( update.messageUuid );
    if( message_it != m_pendingDeliveryAcks.end() )
    {
      ChatMessage& chat_message = message_it.value();
      if( !failUndeliveredCopy( chat_message, update.recipientId ) )
        continue; // delivered in memory meanwhile: its acknowledgment raised the Failed on disk too

      if( !isCopyStillOwed( chat_message ) )
      {
        m_pendingDeliveryAckTicksSinceAttempt.remove( update.messageUuid );
        m_pendingDeliveryAckRelayHops.remove( update.messageUuid );
        m_pendingDeliveryAcks.erase( message_it );
      }
    }

    auto last_it = m_lastMessageByChatId.find( update.groupId );
    if( last_it != m_lastMessageByChatId.end() && last_it.value().messageUuid() == update.messageUuid )
      last_it.value().updateRecipientState( update.recipientId, ReceiptState::Failed );
    to_announce.append( &update );
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << to_announce.size() << "copy(ies) given up, undelivered for"
                     << m_databaseConfig.queuedCopyMaxActiveDays << "active day(s)";
  for( const ChatMessageReceiptUpdate* update : std::as_const( to_announce ) )
    emit chatMessageReceiptChanged( update->groupId, update->messageUuid, update->recipientId, ReceiptState::Failed, now,
                                    ChatMessageReceiptReason::WaitedTooLong, update->summary );
  for( const ChatMessageReceiptUpdate* update : std::as_const( to_announce ) )
    dropOwedChange( update->messageUuid, update->recipientId ); // a copy given up: there is nothing to change on that side
}

void Core::onOwedActsGivenUp( const QList<GivenUpOwedAct>& given_up )
{
  for( const GivenUpOwedAct& act : given_up )
  {
    VNumberSet recipient;
    recipient.add( act.recipientId );
    if( act.act == GivenUpOwedAct::Act::Change )
    {
      purgeQueuedChanges( act.messageUuid, recipient );
      dropOwedChange( act.messageUuid, act.recipientId );
      continue;
    }
    if( act.act == GivenUpOwedAct::Act::Vote )
    {
      purgeQueuedVotes( act.messageUuid, recipient );
      dropOwedVote( act.messageUuid, act.recipientId );
      continue;
    }

    auto it = m_pendingReactionDeliveries.find( act.messageUuid );
    if( it == m_pendingReactionDeliveries.end() )
      continue;
    purgeQueuedReactions( act.messageUuid, recipient );

    // A set and a removal never wait together: at most one of the two holds the recipient.
    ChatMessage& chat_message = it.value();
    VNumberSet pending_removal = chat_message.pendingReactionRemovalRecipientIds();
    VNumberSet pending_set = chat_message.reaction( ID_LOCAL_USER ).pendingRecipientIds;
    const bool was_removal = pending_removal.remove( act.recipientId );
    const bool was_set = pending_set.remove( act.recipientId );
    if( !was_removal && !was_set )
      continue;
    chat_message.setPendingReactionRemovalRecipientIds( pending_removal );
    if( chat_message.reaction( ID_LOCAL_USER ).isValid() )
      chat_message.setReactionPendingRecipients( ID_LOCAL_USER, pending_set );

    const ChatMessage updated_copy = chat_message;
    if( pending_removal.isEmpty() && pending_set.isEmpty() )
      m_pendingReactionDeliveries.erase( it );
    syncTrackedReactionCopies( updated_copy );
    emit chatMessageReactionPendingChanged( updated_copy.groupId(), updated_copy.messageUuid(), was_removal ? pending_removal : pending_set, was_removal, false );
  }

  if( !given_up.isEmpty() )
    qCDebug( lcCore ) << qPrintable( objectName() ) << given_up.size() << "owed reaction(s), change(s) or vote(s) given up, owed for"
                       << m_databaseConfig.queuedCopyMaxActiveDays << "active day(s)";
}

void Core::onChatMessageReadRequestReceived( VNumber sender_user_id, const Message& message )
{
  bool ok = false;
  const ChatMessageReadRequestPayload payload = ChatMessageReadRequestPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }

  const VNumber chat_id = resolveIncomingChatId( sender_user_id, payload.chatUuid() );
  if( chat_id == ID_INVALID )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "discarding a ChatMessageReadRequest message for an unknown group from user id" << sender_user_id;
    return;
  }

  if( chat_id == ID_DEFAULT_CHAT )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring a read-state request for the room of whoever is online now from user id" << sender_user_id;
    return;
  }

  // Best-effort, as the read it asks for.
  if( isOverStrangerPace( sender_user_id, chat_id, SmartStrangerChatPace::Kind::BestEffort ) )
    return;

  if( payload.messageUuids().isEmpty() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ChatMessageReadRequest from user id" << sender_user_id << "for chat id" << chat_id << "names nothing -- ignoring";
    return;
  }

  emit readStateCheckRequested( sender_user_id, chat_id, payload.messageUuids() );
}

void Core::onReadStateCheckCompleted( VNumber sender_user_id, VNumber chat_id, int asked_count, const QList<QUuid>& read_uuids )
{
  if( read_uuids.isEmpty() )
  {
    // Deliberately silent, not an empty-list reply -- see this method's
    // own doc comment on why an empty ChatMessageReadPayload here would be
    // ambiguous with the "mark all" convention.
    qCDebug( lcCore ) << qPrintable( objectName() ) << "none of the" << asked_count << "message(s) user id" << sender_user_id
                       << "asked about in chat id" << chat_id << "are Read yet -- not replying";
    return;
  }

  const QUuid chat_uuid = resolveOutgoingChatUuid( chat_id );
  for( const ChatMessageReadPayload& reply : ChatMessageReadPayload::inPieces( chat_uuid, read_uuids ) )
    post( sender_user_id, Message( Message::Type::ChatMessageRead, reply.toByteArray() ), SmartOutbox::Kind::Backlog );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "answered a read-state check from user id" << sender_user_id << "for chat id" << chat_id
                     << "--" << read_uuids.size() << "of" << asked_count << "message(s) confirmed Read";
}

void Core::onReadCursorCheckCompleted( VNumber peer_id, VNumber chat_id, const QList<QUuid>& awaiting_uuids )
{
  if( chat_id == ID_DEFAULT_CHAT )
    return; // the room asks nobody what they read

  if( awaiting_uuids.isEmpty() )
    return; // nothing of ours in this chat still needs a receipt from peer_id

  const QUuid chat_uuid = resolveOutgoingChatUuid( chat_id );
  for( const ChatMessageReadRequestPayload& request : ChatMessageReadRequestPayload::inPieces( chat_uuid, awaiting_uuids ) )
    post( peer_id, Message( Message::Type::ChatMessageReadRequest, request.toByteArray() ), SmartOutbox::Kind::Backlog );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "asking user id" << peer_id << "about" << awaiting_uuids.size() << "unacknowledged message(s) in chat id" << chat_id;
}

ChatMessagePayload Core::outgoingChatMessagePayload( const ChatMessage& chat_message ) const
{
  ChatMessagePayload payload( chat_message.messageUuid(), chat_message.text(), resolveOutgoingChatUuid( chat_message.groupId() ),
                              chat_message.timestamp(), chat_message.isAutoResponse(), chat_message.attachment() );

  if( chat_message.isReply() )
    setPayloadReplyTo( payload, chat_message );

  if( chat_message.isForwarded() )
    payload.setForwardedFrom( quotedSenderUuid( chat_message.forwardedFromSenderId(), chat_message.forwardedFromSenderUuid() ),
                              chat_message.forwardedFromSenderName() );

  if( chat_message.isInvitation() )
    payload.setInvitation( chat_message.invitation() );
  if( chat_message.isInvitationAnswer() )
    payload.setInvitationAnswer( chat_message.invitationAnswer() );
  if( chat_message.isPluginInvitation() )
    payload.setPluginInvitation( chat_message.pluginInvitation() );
  if( chat_message.isPluginInvitationAnswer() )
    payload.setPluginInvitationAnswer( chat_message.pluginInvitationAnswer() );
  if( chat_message.isPluginMissedAttempt() && !chat_message.isWrittenHere() )
    payload.setPluginMissedAttempt( chat_message.pluginMissedAttempt() );
  if( chat_message.isPoll() )
    payload.setPoll( outgoingPollBlock( chat_message.poll() ) ); // closed: the author's count travels with it
  payload.setTextFormat( chat_message.textFormat() );
  payload.setMentions( chat_message.mentions() );
  payload.setEditedAt( chat_message.editedAt() );
  payload.setDeletedAt( chat_message.deletedAt() );

  return payload;
}

void Core::markChatMessageSentIfTracked( VNumber recipient_id, const Message& message, VNumber relay_hop_id )
{
  if( message.type() != Message::Type::ChatMessage )
    return;

  bool ok = false;
  const ChatMessagePayload payload = ChatMessagePayload::fromByteArray( message.data(), &ok );
  if( !ok )
    return;

  auto it = m_pendingDeliveryAcks.find( payload.messageUuid() );
  if( it == m_pendingDeliveryAcks.end() )
    return;

  // Before the Pending check -- a retry or a refusal re-route re-dispatches an
  // already-Sent recipient, possibly through another hop; the ack countdown
  // starts again from this dispatch either way.
  m_pendingDeliveryAckTicksSinceAttempt[ payload.messageUuid() ][ recipient_id ] = 0;
  if( relay_hop_id != ID_INVALID )
    m_pendingDeliveryAckRelayHops[ payload.messageUuid() ].insert( recipient_id, relay_hop_id );
  else
    m_pendingDeliveryAckRelayHops[ payload.messageUuid() ].remove( recipient_id );

  ChatMessage& chat_message = it.value();
  if( chat_message.recipientState( recipient_id ) != ReceiptState::Pending )
    return;

  chat_message.updateRecipientState( recipient_id, ReceiptState::Sent );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "chat message" << qPrintable( chat_message.messageUuid().toString( QUuid::WithoutBraces ) ) << "dispatched to user id" << recipient_id;

  announceReceipt( chat_message, recipient_id );
}

void Core::retryUnacknowledgedChatMessages()
{
  for( auto backlog_it = m_rateLimitedRetryBacklogByHop.begin(); backlog_it != m_rateLimitedRetryBacklogByHop.end(); )
  {
    backlog_it.value() -= std::max( 1, m_gossipConfig.relayOriginEnvelopesPerTick ); // a refill's worth drains each tick
    backlog_it = backlog_it.value() <= 0 ? m_rateLimitedRetryBacklogByHop.erase( backlog_it ) : std::next( backlog_it );
  }
  for( auto in_a_row_it = m_rateLimitedRetriesInARow.begin(); in_a_row_it != m_rateLimitedRetriesInARow.end(); )
  {
    const auto pending_it = m_pendingDeliveryAcks.constFind( in_a_row_it.key() );
    QHash<VNumber, QPair<VNumber, int>>& by_recipient = in_a_row_it.value();
    by_recipient.removeIf( [ & ]( const auto& recipient_entry )
    {
      return pending_it == m_pendingDeliveryAcks.constEnd() || pending_it.value().recipientState( recipient_entry.key() ) != ReceiptState::Sent;
    } );
    in_a_row_it = by_recipient.isEmpty() ? m_rateLimitedRetriesInARow.erase( in_a_row_it ) : std::next( in_a_row_it );
  }

  for( auto message_it = m_pendingDeliveryAcks.begin(); message_it != m_pendingDeliveryAcks.end(); ++message_it )
  {
    ChatMessage& chat_message = message_it.value();
    QHash<VNumber, int>& ticks_by_recipient = m_pendingDeliveryAckTicksSinceAttempt[ message_it.key() ];

    for( VNumber recipient_id : chat_message.recipients() )
    {
      if( chat_message.recipientState( recipient_id ) != ReceiptState::Sent )
        continue; // still Pending (already queued, nothing to duplicate) or already Delivered/Read (nothing to retry)

      if( neverAcknowledges( recipient_id ) )
        continue; // no answer will ever come, and each copy again is a new line on its screen

      if( ++ticks_by_recipient[ recipient_id ] < c_chatMessageAckRetryIntervalTicks )
        continue; // still within the grace period -- give the DeliveryAck more time to arrive

      // Reachable right now either directly or through a usable relay
      // hop -- the outbox drain's own answer (outboxRelayHopFor(): none
      // while our own interface has connection problems, so a hop is never
      // blamed for a failure that is ours). Checking only User::Online
      // meant a relayed recipient (never Online by definition) was never
      // retried, so an envelope the hop dropped was lost for good.
      if( m_userManager.findUser( recipient_id ).status() != User::Online && outboxRelayHopFor( recipient_id ) == ID_INVALID )
        continue; // not reachable at all right now -- retried once it is, the countdown keeps running meanwhile

      // No ack within the interval: if it went through a relay, that hop gets
      // one more failure, so the next drain may prefer another candidate.
      const VNumber failed_hop_id = m_pendingDeliveryAckRelayHops.value( message_it.key() ).value( recipient_id, ID_INVALID );
      if( failed_hop_id != ID_INVALID )
        m_relayRoutingTable.recordDeliveryFailed( m_userManager.findUser( recipient_id ).privateUuid(), failed_hop_id );

      post( recipient_id, Message( Message::Type::ChatMessage, outgoingChatMessagePayload( chat_message ).toByteArray() ), SmartOutbox::Kind::Backlog );
      ticks_by_recipient[ recipient_id ] = 0;

      qCDebug( lcCore ) << qPrintable( objectName() ) << "chat message" << qPrintable( chat_message.messageUuid().toString( QUuid::WithoutBraces ) )
                         << "still unacknowledged by user id" << recipient_id << "after" << c_chatMessageAckRetryIntervalTicks << "ticks -- retrying";
    }
  }
}

int Core::scheduleChatMessageRetriesAtNextTick( VNumber user_id )
{
  if( neverAcknowledges( user_id ) )
    return 0; // its copies are never sent again

  int scheduled = 0;
  for( auto message_it = m_pendingDeliveryAcks.cbegin(); message_it != m_pendingDeliveryAcks.cend(); ++message_it )
  {
    if( message_it.value().recipientState( user_id ) != ReceiptState::Sent )
      continue;

    // One short of the interval: the next retryUnacknowledgedChatMessages() pass resends it.
    m_pendingDeliveryAckTicksSinceAttempt[ message_it.key() ][ user_id ] = c_chatMessageAckRetryIntervalTicks - 1;
    ++scheduled;
  }
  return scheduled;
}

bool Core::neverAcknowledges( VNumber recipient_id ) const
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  return m_legacyPeersWithoutReceipts.contains( recipient_id );
#else
  Q_UNUSED( recipient_id );
  return false;
#endif
}

bool Core::retrySoonAfterRateLimitedRefusal( VNumber recipient_id, const Message& inner_message, VNumber hop_id )
{
  if( inner_message.type() != Message::Type::ChatMessage )
    return false;

  bool ok = false;
  const ChatMessagePayload payload = ChatMessagePayload::fromByteArray( inner_message.data(), &ok );
  if( !ok )
    return false;

  const auto pending_it = m_pendingDeliveryAcks.constFind( payload.messageUuid() );
  if( pending_it == m_pendingDeliveryAcks.constEnd() || pending_it.value().recipientState( recipient_id ) != ReceiptState::Sent )
    return false;

  const int retries_in_a_row_max = m_gossipConfig.relayRateLimitedRetriesInARow; // 0: no early retry
  QPair<VNumber, int>& in_a_row = m_rateLimitedRetriesInARow[ payload.messageUuid() ][ recipient_id ];
  if( in_a_row.first != hop_id )
    in_a_row = { hop_id, 0 };
  if( in_a_row.second >= retries_in_a_row_max )
    return false;
  ++in_a_row.second;

  // **Our own per-origin numbers stand for the hop's**: the refusal does not
  // carry the hop's, and every BeeBEEP runs the defaults unless told
  // otherwise. The first retry waits until an empty bucket holds a burst
  // again; each retry already queued behind that hop waits one more tick per
  // refill's worth.
  // In 64 bits: every value the store accepts (up to INT_MAX) keeps its meaning, the wait never wraps.
  const qint64 envelopes_per_tick = std::max( 1, m_gossipConfig.relayOriginEnvelopesPerTick );
  const qint64 refill_ticks = ( std::max<qint64>( 1, m_gossipConfig.relayOriginEnvelopeBurst ) + envelopes_per_tick - 1 ) / envelopes_per_tick;
  int& backlog = m_rateLimitedRetryBacklogByHop[ hop_id ];
  const int wait_ticks = static_cast<int>( std::min<qint64>( refill_ticks + backlog / envelopes_per_tick, c_chatMessageAckRetryIntervalTicks ) );
  ++backlog;
  m_pendingDeliveryAckTicksSinceAttempt[ payload.messageUuid() ][ recipient_id ] = c_chatMessageAckRetryIntervalTicks - wait_ticks;

  qCDebug( lcCore ) << qPrintable( objectName() ) << "chat message" << qPrintable( payload.messageUuid().toString( QUuid::WithoutBraces ) )
                     << "rate-limited by user id" << hop_id << "-- retrying in" << wait_ticks << "ticks (" << in_a_row.second << "of" << retries_in_a_row_max << "in a row)";
  return true;
}

void Core::flushPendingReadAcks()
{
  for( auto sender_it = m_pendingReadAcks.begin(); sender_it != m_pendingReadAcks.end(); )
  {
    const VNumber sender_id = sender_it.key();
    if( ++m_pendingReadAckTicksSinceLastEvent[ sender_id ] < c_readAckFlushDelayTicks )
    {
      ++sender_it; // still within the settle window -- more onMessageMarkedRead() events for this sender may still arrive
      continue;
    }

    const QHash<VNumber, QList<QUuid>>& uuids_by_chat = sender_it.value();
    for( auto chat_it = uuids_by_chat.cbegin(); chat_it != uuids_by_chat.cend(); ++chat_it )
    {
      const QUuid chat_uuid = resolveOutgoingChatUuid( chat_it.key() );
      // **Deliberately deduplicated here, not at each mark**: a scroll
      // through a long unread chat marks thousands, and a search of the
      // growing list at each would be quadratic.
      QList<QUuid> message_uuids;
      message_uuids.reserve( chat_it.value().size() );
      QSet<QUuid> seen;
      for( const QUuid& message_uuid : chat_it.value() )
      {
        if( !seen.contains( message_uuid ) )
        {
          seen.insert( message_uuid );
          message_uuids.append( message_uuid );
        }
      }
      for( const ChatMessageReadPayload& read_ack : ChatMessageReadPayload::inPieces( chat_uuid, message_uuids ) )
        post( sender_id, Message( Message::Type::ChatMessageRead, read_ack.toByteArray() ), SmartOutbox::Kind::Backlog );
    }

    qCDebug( lcCore ) << qPrintable( objectName() ) << "flushed a batched read ack across" << uuids_by_chat.size() << "chat(s) to user id" << sender_id;

    m_pendingReadAckTicksSinceLastEvent.remove( sender_id );
    sender_it = m_pendingReadAcks.erase( sender_it );
  }
}

void Core::sendChatMessageReaction( const QUuid& message_uuid, const QString& emoji )
{
  if( message_uuid.isNull() )
    return;

  if( !emoji.isEmpty() && !ChatMessageReaction::isValidEmoji( emoji ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing to react to message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) ) << "with a string that is not a plausible emoji";
    return;
  }
  // A row written here in another's name was never sent: a reaction would name it to its "sender".
  if( isWrittenHereMessage( message_uuid ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing to react to message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) ) << "-- written here, never sent";
    return;
  }

  emit reactionSendLookupRequested( message_uuid, emoji );
}

void Core::onReactionSendLookupCompleted( const QUuid& message_uuid, const QString& emoji, const QList<ChatMessage>& messages )
{
  if( messages.isEmpty() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "sendChatMessageReaction() found no such message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) ) << "-- nothing to do";
    return;
  }

  ChatMessage chat_message = messages.first();
  if( chat_message.messageUuid() != message_uuid || chat_message.isWrittenHere() )
    return; // the row itself says so too: written here, never sent

  const ChatMessageReaction current_reaction = chat_message.reaction( ID_LOCAL_USER );
  // LastWriterStamp, never the bare clock:
  // ChatMessage::setReaction()/removeReaction() are last-writer-wins on
  // this timestamp, per reactor, so a reaction left behind under a date
  // in the future could never be changed or removed again, and one made
  // from a clock in the past would be discarded as stale by whoever
  // already holds the earlier one.
  const QDateTime now = LastWriterStamp::next( m_clockGuard.nowUtc(), current_reaction.timestamp );

  // The toggle rule -- see sendChatMessageReaction()'s own doc comment.
  QString new_emoji = emoji;
  if( !emoji.isEmpty() && current_reaction.isValid() && current_reaction.emoji == emoji )
    new_emoji.clear();

  if( new_emoji.isEmpty() )
  {
    if( !current_reaction.isValid() )
      return; // nothing to remove

    chat_message.removeReaction( ID_LOCAL_USER, now );
  }
  else
  {
    chat_message.setReaction( ID_LOCAL_USER, new_emoji, now );
  }

  QUuid group_uuid;
  VNumberSet recipients;
  if( !resolveChatParticipants( chat_message.groupId(), &group_uuid, &recipients ) )
    recipients.clear(); // an unresolvable chat (a peer removed since) -- the reaction is still ours to keep locally

  // **In the room, to the author only**: one copy per reaction instead of
  // one per person online, seen by the author and by us. Only while the
  // author is in the room right now; otherwise kept here, never queued.
  if( chat_message.groupId() == ID_DEFAULT_CHAT )
  {
    const VNumber author_id = chat_message.senderId();
    const bool author_in_room = author_id != ID_LOCAL_USER && recipients.contains( author_id );
    recipients.clear();
    if( author_in_room )
      recipients.add( author_id );
  }

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  for( VNumber recipient_id : recipients.toList() )
  {
    if( isLegacyPeer( recipient_id ) )
      recipients.remove( recipient_id ); // never even enqueued for a 5.x peer -- see isLegacyPeer()'s own doc comment
  }
#endif

  purgeQueuedReactions( message_uuid, recipients );

  const Message wire_message( Message::Type::ChatMessageReaction, ChatMessageReactionPayload( message_uuid, group_uuid, new_emoji, now ).toByteArray() );

  if( new_emoji.isEmpty() )
  {
    chat_message.setPendingReactionRemovalRecipientIds( recipients );
  }
  else
  {
    chat_message.setReactionPendingRecipients( ID_LOCAL_USER, recipients );
    chat_message.setPendingReactionRemovalRecipientIds( VNumberSet() ); // a new set supersedes any removal still on its way
  }

  if( recipients.isEmpty() )
    m_pendingReactionDeliveries.remove( message_uuid );
  else
    m_pendingReactionDeliveries.insert( message_uuid, chat_message );

  syncTrackedReactionCopies( chat_message );
  updateLastReaction( chat_message, ID_LOCAL_USER, new_emoji, now );

  qCDebug( lcCore ) << qPrintable( objectName() ) << ( new_emoji.isEmpty() ? "removed own reaction from message" : "reacted to message" )
                     << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) ) << "-- queued for" << recipients.size() << "recipient(s)";

  emit chatMessageReactionChanged( chat_message.groupId(), message_uuid, chat_message.senderId(), ID_LOCAL_USER, new_emoji, new_emoji.isEmpty(), now );
  emit chatMessageReactionPendingChanged( chat_message.groupId(), message_uuid, recipients, new_emoji.isEmpty(), true );

  // **Last of all**, for two reasons that only appeared once the write
  // stopped waiting for a tick (Core::post(, SmartOutbox::Kind::Fresh )): the write runs
  // markReactionDispatchedIfTracked(), which reads
  // m_pendingReactionDeliveries -- filled above -- and which announces
  // the *drained* set itself. Sending any earlier would write the drained
  // set first and the still-pending one after it, leaving the database,
  // and the badge, saying "pending" for ever.
  for( VNumber recipient_id : recipients )
    post( recipient_id, wire_message, SmartOutbox::Kind::Fresh );
}

void Core::onChatMessageReactionReceived( VNumber sender_user_id, const Message& message )
{
  bool ok = false;
  const ChatMessageReactionPayload payload = ChatMessageReactionPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }

  const VNumber chat_id = resolveIncomingChatId( sender_user_id, payload.groupUuid() );
  if( chat_id == ID_INVALID )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "discarding a ChatMessageReaction for an unknown group from user id" << sender_user_id;
    return;
  }

  if( !payload.groupUuid().isNull() )
  {
    const Group group = m_groupManager.findGroup( chat_id );
    if( group.isValid() && group.groupType() == Group::CustomGroup && !group.hasUser( sender_user_id ) )
    {
      qCWarning( lcCore ) << qPrintable( objectName() ) << "discarding a ChatMessageReaction from user id" << sender_user_id << "who is not a member of group id" << chat_id;
      return;
    }
  }

  // Best-effort: a reaction is never acknowledged, so one over a non-contact's pace is lost.
  if( isOverStrangerPace( sender_user_id, chat_id, SmartStrangerChatPace::Kind::BestEffort ) )
    return;

  emit reactionApplyLookupRequested( sender_user_id, chat_id, payload.messageUuid(), payload.emoji(), payload.timestamp() );
}

void Core::onReactionApplyLookupCompleted( VNumber sender_user_id, VNumber chat_id, const QUuid& message_uuid, const QString& emoji, const QDateTime& timestamp, const QList<ChatMessage>& messages )
{
  if( messages.isEmpty() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "discarding a reaction from user id" << sender_user_id << "to unknown message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) );
    return;
  }

  ChatMessage chat_message = messages.first();
  if( chat_message.messageUuid() != message_uuid || chat_message.groupId() != chat_id )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "discarding a reaction from user id" << sender_user_id << "naming chat id" << chat_id << "for a message that belongs to chat id" << chat_message.groupId();
    return;
  }

  const QDateTime effective_timestamp = timestamp.isValid() ? timestamp : m_clockGuard.nowUtc();
  const bool changed = emoji.isEmpty()
    ? chat_message.removeReaction( sender_user_id, effective_timestamp )
    : chat_message.setReaction( sender_user_id, emoji, effective_timestamp );

  if( !changed )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring a stale or duplicate reaction from user id" << sender_user_id << "on message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) );
    return;
  }

  syncTrackedReactionCopies( chat_message );
  updateLastReaction( chat_message, sender_user_id, emoji, effective_timestamp );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << sender_user_id << ( emoji.isEmpty() ? "removed their reaction from message" : "reacted to message" )
                     << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) );

  emit chatMessageReactionChanged( chat_id, message_uuid, chat_message.senderId(), sender_user_id, emoji, emoji.isEmpty(), effective_timestamp );
}

void Core::markReactionDispatchedIfTracked( VNumber recipient_id, const Message& message )
{
  if( message.type() != Message::Type::ChatMessageReaction )
    return;

  bool ok = false;
  const ChatMessageReactionPayload payload = ChatMessageReactionPayload::fromByteArray( message.data(), &ok );
  if( !ok )
    return;

  auto it = m_pendingReactionDeliveries.find( payload.messageUuid() );
  if( it == m_pendingReactionDeliveries.end() )
    return;

  ChatMessage& chat_message = it.value();
  bool drained = false;

  if( payload.isRemoval() )
  {
    VNumberSet pending_removal = chat_message.pendingReactionRemovalRecipientIds();
    drained = pending_removal.remove( recipient_id );
    chat_message.setPendingReactionRemovalRecipientIds( pending_removal );
  }
  else
  {
    const ChatMessageReaction own_reaction = chat_message.reaction( ID_LOCAL_USER );
    if( own_reaction.isValid() && own_reaction.emoji == payload.emoji() ) // purgeQueuedReactions() makes a mismatch near-impossible, still never drain the wrong intent
    {
      VNumberSet pending_set = own_reaction.pendingRecipientIds;
      drained = pending_set.remove( recipient_id );
      chat_message.setReactionPendingRecipients( ID_LOCAL_USER, pending_set );
    }
  }

  if( !drained )
    return;

  const ChatMessage updated_copy = chat_message;
  const bool nobody_pending = updated_copy.pendingReactionRemovalRecipientIds().isEmpty()
    && updated_copy.reaction( ID_LOCAL_USER ).pendingRecipientIds.isEmpty();
  if( nobody_pending )
    m_pendingReactionDeliveries.erase( it );

  syncTrackedReactionCopies( updated_copy );

  const VNumberSet still_owed = payload.isRemoval() ? updated_copy.pendingReactionRemovalRecipientIds()
                                                    : updated_copy.reaction( ID_LOCAL_USER ).pendingRecipientIds;
  emit chatMessageReactionPendingChanged( updated_copy.groupId(), updated_copy.messageUuid(), still_owed, payload.isRemoval(), false );
}

void Core::purgeQueuedReactions( const QUuid& message_uuid, const VNumberSet& recipient_ids )
{
  for( VNumber recipient_id : recipient_ids )
  {
    if( m_outbox.countFor( recipient_id ) == 0 )
      continue;

    QList<OutboxEntry> queued = m_outbox.takeEntriesFor( recipient_id );
    const auto is_stale_reaction = [ &message_uuid ]( const OutboxEntry& queued_entry )
    {
      if( queued_entry.message.type() != Message::Type::ChatMessageReaction )
        return false;
      bool ok = false;
      const ChatMessageReactionPayload payload = ChatMessageReactionPayload::fromByteArray( queued_entry.message.data(), &ok );
      return ok && payload.messageUuid() == message_uuid;
    };
    queued.erase( std::remove_if( queued.begin(), queued.end(), is_stale_reaction ), queued.end() );
    m_outbox.requeueFront( recipient_id, queued );
  }
}

void Core::syncTrackedReactionCopies( const ChatMessage& message )
{
  auto ack_it = m_pendingDeliveryAcks.find( message.messageUuid() );
  if( ack_it != m_pendingDeliveryAcks.end() )
    ack_it.value().copyReactionStateFrom( message );

  auto reaction_it = m_pendingReactionDeliveries.find( message.messageUuid() );
  if( reaction_it != m_pendingReactionDeliveries.end() )
    reaction_it.value().copyReactionStateFrom( message );
}

void Core::updateLastReaction( const ChatMessage& message, VNumber reactor_id, const QString& emoji, const QDateTime& timestamp )
{
  const VNumber chat_id = message.groupId();
  const ChatLastReaction stored = m_lastReactionByChatId.value( chat_id );

  if( emoji.isEmpty() )
  {
    if( stored.isValid() && stored.messageUuid == message.messageUuid() && stored.reactorId == reactor_id )
      m_lastReactionByChatId.remove( chat_id );
  }
  else if( !stored.isValid() || !stored.timestamp.isValid() || timestamp >= stored.timestamp )
  {
    ChatLastReaction last_reaction;
    last_reaction.messageUuid = message.messageUuid();
    last_reaction.messageSenderId = message.senderId();
    last_reaction.reactorId = reactor_id;
    last_reaction.emoji = emoji;
    last_reaction.timestamp = timestamp;
    m_lastReactionByChatId.insert( chat_id, last_reaction );
  }
}
