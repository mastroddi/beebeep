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
 * @file CoreMessageChange.cpp
 * @brief Core member implementations for the sender's own changes to a
 * message already sent -- its edit and its deletion for everyone --
 * on both sides: the sender's judgment, delivery, retry and restart, and
 * the receiver's checks and side effects.
 *
 * Split by topic like CoreChat.cpp -- same single Core class, same Core.h.
 */

#include "Core.h"
#include "ChatMessageChangeAckPayload.h"
#include "ChatMessageDeletePayload.h"
#include "ChatMessageEditPayload.h"
#include "ChatMessagePayload.h"
#include "ChatPollClosePayload.h"
#include "LastWriterStamp.h"
#include "Log.h"
#include "MessageChangeConfigStore.h"
#include "TextRules.h"

#include <QDateTime>

#include <algorithm>

namespace
{

/**
 * How many onTickEvent() ticks a change sent to a recipient may wait for
 * its acknowledgment before retryUnacknowledgedChanges() sends it again to
 * a recipient reachable now -- the chat message's own retry interval
 * (about 30 seconds), for the same reasons: well above a round trip,
 * short enough to be "quick".
 */
constexpr int c_changeAckRetryIntervalTicks = 30;

/** @brief The message a ChatMessageEdit, ChatMessageDelete or ChatPollClose names, and its chat; false when it does not decode. */
bool readChangeTarget( const Message& message, QUuid* out_message_uuid, QUuid* out_group_uuid )
{
  bool ok = false;
  if( message.type() == Message::Type::ChatPollClose )
  {
    const ChatPollClosePayload payload = ChatPollClosePayload::fromByteArray( message.data(), &ok );
    *out_message_uuid = payload.messageUuid();
    *out_group_uuid = payload.groupUuid();
  }
  else if( message.type() == Message::Type::ChatMessageDelete )
  {
    const ChatMessageDeletePayload payload = ChatMessageDeletePayload::fromByteArray( message.data(), &ok );
    *out_message_uuid = payload.messageUuid();
    *out_group_uuid = payload.groupUuid();
  }
  else if( message.type() == Message::Type::ChatMessageEdit )
  {
    const ChatMessageEditPayload payload = ChatMessageEditPayload::fromByteArray( message.data(), &ok );
    *out_message_uuid = payload.messageUuid();
    *out_group_uuid = payload.groupUuid();
  }
  return ok;
}

/** @brief Two stamps of one change, compared to the millisecond the wire carries. */
bool sameStamp( const QDateTime& a, const QDateTime& b )
{
  return a.isValid() == b.isValid() && ( !a.isValid() || a.toMSecsSinceEpoch() == b.toMSecsSinceEpoch() );
}

/** @brief Which change an own message's owed change is, read from the message as it is now: deleted, else a closed poll, else an edit. */
ChatMessageChangeAckPayload::Kind currentChangeKind( const ChatMessage& message )
{
  if( message.isDeleted() )
    return ChatMessageChangeAckPayload::Kind::Delete;
  if( message.isPoll() && message.poll().isClosed() )
    return ChatMessageChangeAckPayload::Kind::Close;
  return ChatMessageChangeAckPayload::Kind::Edit;
}

/** @brief The stamp of the change currentChangeKind() names. */
QDateTime currentChangeStamp( const ChatMessage& message )
{
  switch( currentChangeKind( message ) )
  {
  case ChatMessageChangeAckPayload::Kind::Delete: return message.deletedAt();
  case ChatMessageChangeAckPayload::Kind::Close: return message.poll().closedAt();
  default: return message.editedAt();
  }
}

/** @brief The change's name in a log line. */
const char* changeName( const ChatMessage& message )
{
  switch( currentChangeKind( message ) )
  {
  case ChatMessageChangeAckPayload::Kind::Delete: return "deletion";
  case ChatMessageChangeAckPayload::Kind::Close: return "poll closing";
  default: return "edit";
  }
}

} // anonymous namespace

void Core::setMessageChangeConfig( const MessageChangeConfig& message_change_config )
{
  const bool changed = message_change_config.messageEditWindowSecs != m_messageChangeConfig.messageEditWindowSecs
                       || message_change_config.messageDeleteWindowSecs != m_messageChangeConfig.messageDeleteWindowSecs;
  m_messageChangeConfig = message_change_config;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "an own message may be edited for" << m_messageChangeConfig.messageEditWindowSecs
                     << "s and deleted for everyone for" << m_messageChangeConfig.messageDeleteWindowSecs << "s after it was written (0: never)";
  if( changed )
    emit messageChangeConfigChanged();
}

bool Core::isParameterLocked( const QString& name ) const
{
  return m_lockedParameters.contains( name );
}

void Core::lockParameters( const QStringList& names )
{
  m_lockedParameters = names;
  if( !names.isEmpty() )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "the administrator's rc sets" << names << "-- locked";
}

// The sender

void Core::editChatMessage( const QUuid& message_uuid, const QString& text, const QList<QUuid>& mention_hints )
{
  if( message_uuid.isNull() )
    return;

  emit ownEditLookupRequested( message_uuid, text, mention_hints );
}

void Core::deleteChatMessageForEveryone( const QUuid& message_uuid )
{
  if( message_uuid.isNull() )
    return;

  emit ownDeleteLookupRequested( message_uuid );
}

SmartMessageChange::Refusal Core::editRefusalFor( const ChatMessage& message ) const
{
  if( message.groupId() == ID_DEFAULT_CHAT && !m_beepSendAllowed )
    return SmartMessageChange::Refusal::TurnedOff; // an edit is a new text sent: only receiving in the room
  const ChatMessage fresh = withResidentReceipts( message );
  return SmartMessageChange::editRefusal( fresh, m_clockGuard.nowUtc(), m_messageChangeConfig,
                                          SmartMessageChange::mayHaveArrived( fresh, m_copiesLeftBeforeStart.value( message.messageUuid() ) ) );
}

SmartMessageChange::Refusal Core::deleteRefusalFor( const ChatMessage& message ) const
{
  const ChatMessage fresh = withResidentReceipts( message );
  return SmartMessageChange::deleteRefusal( fresh, m_clockGuard.nowUtc(), m_messageChangeConfig,
                                            SmartMessageChange::mayHaveArrived( fresh, m_copiesLeftBeforeStart.value( message.messageUuid() ) ) );
}

ChatMessage Core::withResidentReceipts( const ChatMessage& stored ) const
{
  ChatMessage fresh = stored;
  const auto ack_it = m_pendingDeliveryAcks.constFind( stored.messageUuid() );
  if( ack_it == m_pendingDeliveryAcks.constEnd() )
    return fresh;

  // In memory the states are a write ahead of the database's.
  for( VNumber recipient_id : ack_it.value().recipients() )
    fresh.restoreRecipientInfo( ack_it.value().recipientInfo( recipient_id ) );
  for( VNumber recipient_id : stored.recipients() )
  {
    if( !ack_it.value().recipients().contains( recipient_id ) && stored.recipientState( recipient_id ) != ReceiptState::Delivered
        && stored.recipientState( recipient_id ) != ReceiptState::Read )
      fresh.removeRecipient( recipient_id ); // withdrawn in memory, its row not yet written
  }
  return fresh;
}

void Core::onOwnEditLookupCompleted( const QUuid& message_uuid, const QString& typed_text, const QList<QUuid>& mention_hints, const QList<ChatMessage>& messages )
{
  const auto found = std::ranges::find_if( messages, [ &message_uuid ]( const ChatMessage& candidate ) { return candidate.messageUuid() == message_uuid; } );
  ChatMessage message = found != messages.cend() ? withResidentReceipts( *found ) : ChatMessage();
  // Its ends trimmed as a new text's, before the rules: only spaces added around it is no change. A code keeps every character.
  const QString text = message.isCode() ? typed_text : TextRules::outgoingChatText( typed_text );
  const bool may_have_arrived = SmartMessageChange::mayHaveArrived( message, m_copiesLeftBeforeStart.value( message_uuid ) );
  const SmartMessageChange::Refusal refusal = SmartMessageChange::editRefusal( message, text, m_clockGuard.nowUtc(), m_messageChangeConfig, may_have_arrived,
                                                                                         maxDefaultChatTextBytes() );
  if( refusal != SmartMessageChange::Refusal::None )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refusing to edit message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) )
                       << "--" << qPrintable( SmartMessageChange::refusalWord( refusal ) );
    emit chatMessageChangeRefused( message_uuid, false, refusal );
    return;
  }

  // An edit keeps the kind: a code stays code, its line endings LF and never read for mentions.
  message.setText( message.isCode() ? ChatTextFormat::normalizedCode( text ) : text );
  message.setMentions( message.isCode() ? QList<ChatMention>() : scanMentions( message.groupId(), text, mention_hints ) );
  // **No mark for what nobody saw**: rewritten before any copy left, the
  // message simply leaves as written now.
  message.setEditedAt( SmartMessageChange::needsEditStamp( may_have_arrived ) ? LastWriterStamp::next( m_clockGuard.nowUtc(), message.editedAt() ) : QDateTime() );
  // Our own edit is shown at its own stamp -- our clock -- never before the message.
  message.setChangeShownAt( message.editedAt().isValid() ? std::max( message.editedAt(), message.timestamp() ) : QDateTime() );
  carryOutOwnChange( message, false );
}

void Core::onOwnDeleteLookupCompleted( const QUuid& message_uuid, const QList<ChatMessage>& messages )
{
  const auto found = std::ranges::find_if( messages, [ &message_uuid ]( const ChatMessage& candidate ) { return candidate.messageUuid() == message_uuid; } );
  const ChatMessage original = found != messages.cend() ? withResidentReceipts( *found ) : ChatMessage();
  const bool may_have_arrived = SmartMessageChange::mayHaveArrived( original, m_copiesLeftBeforeStart.value( message_uuid ) );
  const SmartMessageChange::Refusal refusal = SmartMessageChange::deleteRefusal( original, m_clockGuard.nowUtc(), m_messageChangeConfig, may_have_arrived );
  if( refusal != SmartMessageChange::Refusal::None )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refusing to delete message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) )
                       << "for everyone --" << qPrintable( SmartMessageChange::refusalWord( refusal ) );
    emit chatMessageChangeRefused( message_uuid, true, refusal );
    return;
  }

  // Above its creation and its last edit: a deletion is the last word.
  const QDateTime floor = std::max( original.timestamp(), original.editedAt().isValid() ? original.editedAt() : original.timestamp() );
  QList<QUuid> transfer_peer_uuids;
  for( VNumber recipient_id : original.recipients() )
  {
    const User recipient = m_userManager.findUser( recipient_id );
    if( recipient.isValid() )
      transfer_peer_uuids.append( recipient.privateUuid() );
  }
  forgetAroundDeletedMessage( original, transfer_peer_uuids );

  ChatMessage message = original;
  message.markDeletedForEveryone( LastWriterStamp::next( m_clockGuard.nowUtc(), floor ) );
  message.setChangeShownAt( std::max( message.deletedAt(), message.timestamp() ) ); // our own deletion: its stamp, our clock
  carryOutOwnChange( message, true );
}

void Core::carryOutOwnChange( ChatMessage message, bool is_delete )
{
  const QUuid message_uuid = message.messageUuid();
  const VNumber chat_id = message.groupId();
  const bool in_room = chat_id == ID_DEFAULT_CHAT;
  // A poll is never edited: the one change of a poll not deleted is its closing.
  const bool is_close = !is_delete && message.isPoll();
  const VNumberSet left_before_start = m_copiesLeftBeforeStart.value( message_uuid );

  VNumberSet rewrite_ids;
  VNumberSet withdraw_ids;
  VNumberSet owed_ids;
  VNumberSet send_now_ids;
  VNumberSet legacy_ids;
  for( VNumber recipient_id : message.recipients() )
  {
    if( recipient_id == ID_LOCAL_USER )
      continue;

    bool is_legacy = false;
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
    is_legacy = isLegacyPeer( recipient_id ); // nothing of a change is ever sent through the bridge
#endif
    switch( SmartMessageChange::treatmentOf( message.recipientState( recipient_id ), left_before_start.contains( recipient_id ), is_delete ) )
    {
    case SmartMessageChange::Treatment::Rewrite:
      rewrite_ids.add( recipient_id ); // never left: a 5.x peer too receives it as written now
      break;
    case SmartMessageChange::Treatment::Withdraw:
      withdraw_ids.add( recipient_id );
      break;
    case SmartMessageChange::Treatment::Hold:
      if( is_legacy )
        legacy_ids.add( recipient_id );
      else if( !in_room )
      {
        owed_ids.add( recipient_id ); // the room's copy is not tracked once it left: nothing to wait for
        rewrite_ids.add( recipient_id ); // queued again by a restart or a retry: it leaves as the message is now
      }
      break;
    case SmartMessageChange::Treatment::SendNow:
      if( is_legacy )
        legacy_ids.add( recipient_id );
      else if( !in_room )
      {
        owed_ids.add( recipient_id );
        send_now_ids.add( recipient_id );
      }
      else if( m_userManager.findUser( recipient_id ).status() == User::Online )
        send_now_ids.add( recipient_id ); // best effort, never owed
      break;
    case SmartMessageChange::Treatment::Nothing:
      break;
    }
  }

  // The resident copies: what a retry, a rewrite or a restart sends is the
  // message as it is now -- never the deleted words, never the old text.
  auto ack_it = m_pendingDeliveryAcks.find( message_uuid );
  if( ack_it != m_pendingDeliveryAcks.end() )
  {
    ChatMessage& tracked = ack_it.value();
    if( is_delete )
    {
      tracked.markDeletedForEveryone( message.deletedAt() );
      tracked.setChangeShownAt( message.changeShownAt() );
    }
    else if( is_close )
    {
      tracked.setPoll( message.poll() );
    }
    else
    {
      tracked.setText( message.text() );
      tracked.setMentions( message.mentions() );
      tracked.setEditedAt( message.editedAt() );
      tracked.setChangeShownAt( message.changeShownAt() );
    }
    for( VNumber recipient_id : withdraw_ids )
      static_cast<void>( dropUndeliveredCopy( tracked, recipient_id ) );

    if( !rewrite_ids.isEmpty() )
    {
      const Message rewritten( Message::Type::ChatMessage, outgoingChatMessagePayload( tracked ).toByteArray() );
      for( VNumber recipient_id : rewrite_ids )
        rewriteQueuedChatMessage( recipient_id, message_uuid, rewritten );
    }

    if( !isCopyStillOwed( tracked ) )
    {
      m_pendingDeliveryAcks.erase( ack_it );
      m_pendingDeliveryAckTicksSinceAttempt.remove( message_uuid );
      m_pendingDeliveryAckRelayHops.remove( message_uuid );
      m_defaultChatCopySentAt.remove( message_uuid );
    }
  }
  for( VNumber recipient_id : withdraw_ids )
    message.removeRecipient( recipient_id );

  purgeQueuedChanges( message_uuid, message.recipients() ); // the change below supersedes any still queued
  if( is_delete )
    purgeQueuedReactions( message_uuid, message.recipients() );

  message.setPendingChangeRecipientIds( owed_ids );
  m_pendingChangeTicksSinceAttempt.remove( message_uuid );
  if( owed_ids.isEmpty() )
    m_pendingChangeDeliveries.remove( message_uuid );
  else
    m_pendingChangeDeliveries.insert( message_uuid, message );

  auto last_it = m_lastMessageByChatId.find( chat_id );
  if( last_it != m_lastMessageByChatId.end() && last_it.value().messageUuid() == message_uuid )
    last_it.value() = message;

  qCDebug( lcCore ) << qPrintable( objectName() ) << ( is_delete ? "deleted own message" : is_close ? "closed own poll" : "edited own message" ) << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) )
                     << "for everyone --" << send_now_ids.size() << "sent now," << owed_ids.size() << "owed," << rewrite_ids.size() << "rewritten,"
                     << withdraw_ids.size() << "withdrawn," << legacy_ids.size() << "on BeeBEEP 5";

  if( !withdraw_ids.isEmpty() )
    emit chatMessageRecipientsWithdrawn( chat_id, message_uuid, withdraw_ids, ChatMessageWithdrawalReason::DeletedBySender );
  if( is_delete )
    emit chatMessageDeleted( chat_id, message_uuid, ID_LOCAL_USER, message.deletedAt(), message.changeShownAt() );
  else if( is_close )
    emit chatPollClosed( chat_id, message_uuid, message.poll().closedAt(), message.poll().votes(), message.poll().absentees(), message.poll().recordKnown() );
  else
    emit chatMessageEdited( chat_id, message_uuid, message.text(), message.mentions(), false, message.editedAt(), message.changeShownAt() );
  if( !in_room )
    emit chatMessageChangePendingChanged( chat_id, message_uuid, owed_ids, true );
  // A BeeBEEP 5 peer read the poll as text and never votes: there is no closing to miss.
  if( !legacy_ids.isEmpty() && !is_close )
    emit chatMessageChangeMissedLegacyPeers( chat_id, message_uuid, legacy_ids, is_delete );

  // **Last of all**, as a reaction's send: a write to a reachable peer
  // happens inside post(), and its bookkeeping must find the tracking above.
  const Message wire_message = changeWireMessage( message );
  for( VNumber recipient_id : send_now_ids )
  {
    if( in_room )
      post( recipient_id, wire_message, SmartOutbox::Kind::Fresh );
    else
      postOwedChange( message, recipient_id, SmartOutbox::Kind::Fresh );
  }
}

Message Core::changeWireMessage( const ChatMessage& message ) const
{
  const QUuid group_uuid = resolveOutgoingChatUuid( message.groupId() );
  if( message.isDeleted() )
    return Message( Message::Type::ChatMessageDelete, ChatMessageDeletePayload( message.messageUuid(), group_uuid, message.deletedAt() ).toByteArray() );
  if( message.isPoll() && message.poll().isClosed() )
  {
    const ChatPollBlock block = outgoingPollBlock( message.poll() );
    return Message( Message::Type::ChatPollClose,
                    ChatPollClosePayload( message.messageUuid(), group_uuid, message.poll().closedAt(), block.ballots, block.electors, block.recordKnown ).toByteArray() );
  }

  ChatMessageEditPayload payload( message.messageUuid(), group_uuid, message.text(), message.editedAt() );
  payload.setMentions( message.mentions() );
  return Message( Message::Type::ChatMessageEdit, payload.toByteArray() );
}

void Core::rewriteQueuedChatMessage( VNumber recipient_id, const QUuid& message_uuid, const Message& wire_message )
{
  if( m_outbox.countFor( recipient_id ) == 0 )
    return;

  // In place: the queue's order is the order the recipient reads them in.
  QList<OutboxEntry> queued = m_outbox.takeEntriesFor( recipient_id );
  for( OutboxEntry& queued_entry : queued )
  {
    if( queued_entry.message.type() != Message::Type::ChatMessage )
      continue;
    bool ok = false;
    if( ChatMessagePayload::fromByteArray( queued_entry.message.data(), &ok ).messageUuid() == message_uuid && ok )
      queued_entry.message = wire_message;
  }
  m_outbox.requeueFront( recipient_id, queued );
}

void Core::purgeQueuedChanges( const QUuid& message_uuid, const VNumberSet& recipient_ids )
{
  for( VNumber recipient_id : recipient_ids )
  {
    m_outbox.removeIf( recipient_id, [ &message_uuid ]( const Message& queued )
    {
      QUuid queued_uuid;
      QUuid queued_group_uuid;
      return readChangeTarget( queued, &queued_uuid, &queued_group_uuid ) && queued_uuid == message_uuid;
    } );
  }
}

void Core::postOwedChange( const ChatMessage& message, VNumber recipient_id, SmartOutbox::Kind kind )
{
  m_pendingChangeTicksSinceAttempt[ message.messageUuid() ][ recipient_id ] = 0;
  post( recipient_id, changeWireMessage( message ), kind );
}

void Core::releaseHeldChange( const QUuid& message_uuid, VNumber recipient_id )
{
  m_copiesLeftBeforeStart[ message_uuid ].remove( recipient_id ); // acknowledged now: its own state says it from here on
  if( m_copiesLeftBeforeStart.value( message_uuid ).isEmpty() )
    m_copiesLeftBeforeStart.remove( message_uuid );

  const auto it = m_pendingChangeDeliveries.constFind( message_uuid );
  if( it == m_pendingChangeDeliveries.constEnd() || !it.value().pendingChangeRecipientIds().contains( recipient_id ) )
    return;
  if( m_pendingChangeTicksSinceAttempt.value( message_uuid ).contains( recipient_id ) )
    return; // already sent: its own retry runs

  qCDebug( lcCore ) << qPrintable( objectName() ) << "message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) ) << "acknowledged by user id" << recipient_id
                     << "-- its held" << changeName( it.value() ) << "leaves now";
  postOwedChange( it.value(), recipient_id, SmartOutbox::Kind::Fresh );
}

void Core::dropOwedChange( const QUuid& message_uuid, VNumber recipient_id )
{
  auto it = m_pendingChangeDeliveries.find( message_uuid );
  if( it == m_pendingChangeDeliveries.end() )
    return;

  VNumberSet owed = it.value().pendingChangeRecipientIds();
  if( !owed.remove( recipient_id ) )
    return;

  const VNumber chat_id = it.value().groupId();
  m_pendingChangeTicksSinceAttempt[ message_uuid ].remove( recipient_id );
  if( owed.isEmpty() )
  {
    m_pendingChangeDeliveries.erase( it );
    m_pendingChangeTicksSinceAttempt.remove( message_uuid );
  }
  else
  {
    it.value().setPendingChangeRecipientIds( owed );
  }
  emit chatMessageChangePendingChanged( chat_id, message_uuid, owed, false );
}

bool Core::requeuePendingChange( const ChatMessage& chat_message )
{
  const QUuid message_uuid = chat_message.messageUuid();
  const VNumberSet owed = chat_message.pendingChangeRecipientIds();
  if( owed.isEmpty() || chat_message.senderId() != ID_LOCAL_USER || m_pendingChangeDeliveries.contains( message_uuid ) )
    return false;

  // A recipient this installation no longer knows can never be reached:
  // pruned, as a reaction's.
  VNumberSet kept;
  for( VNumber recipient_id : owed )
  {
    if( m_userManager.findUser( recipient_id ).isValid() )
      kept.add( recipient_id );
  }

  ChatMessage tracked = chat_message;
  tracked.setPendingChangeRecipientIds( kept );
  if( !kept.isEmpty() )
    m_pendingChangeDeliveries.insert( message_uuid, tracked );
  if( kept.size() != owed.size() )
    emit chatMessageChangePendingChanged( chat_message.groupId(), message_uuid, kept, false );

  // Acknowledged copies get the change now; the others still wait for
  // their message's acknowledgment (releaseHeldChange()).
  for( VNumber recipient_id : kept )
  {
    const ReceiptState state = chat_message.recipientState( recipient_id );
    if( state == ReceiptState::Delivered || state == ReceiptState::Read )
      postOwedChange( tracked, recipient_id, SmartOutbox::Kind::Backlog );
  }
  return !kept.isEmpty();
}

void Core::retryUnacknowledgedChanges()
{
  for( auto message_it = m_pendingChangeTicksSinceAttempt.begin(); message_it != m_pendingChangeTicksSinceAttempt.end(); ++message_it )
  {
    const auto tracked_it = m_pendingChangeDeliveries.constFind( message_it.key() );
    if( tracked_it == m_pendingChangeDeliveries.constEnd() )
      continue;

    for( auto recipient_it = message_it.value().begin(); recipient_it != message_it.value().end(); ++recipient_it )
    {
      if( ++recipient_it.value() < c_changeAckRetryIntervalTicks )
        continue;

      const VNumber recipient_id = recipient_it.key();
      if( m_userManager.findUser( recipient_id ).status() != User::Online && outboxRelayHopFor( recipient_id ) == ID_INVALID )
        continue; // not reachable now: retried once it is

      recipient_it.value() = 0;
      post( recipient_id, changeWireMessage( tracked_it.value() ), SmartOutbox::Kind::Backlog );
      qCDebug( lcCore ) << qPrintable( objectName() ) << changeName( tracked_it.value() ) << "of message"
                         << qPrintable( message_it.key().toString( QUuid::WithoutBraces ) ) << "still unacknowledged by user id" << recipient_id << "-- retrying";
    }
  }
}

void Core::markChangeDispatchedIfTracked( VNumber recipient_id, const Message& message )
{
  if( message.type() != Message::Type::ChatMessageEdit && message.type() != Message::Type::ChatMessageDelete && message.type() != Message::Type::ChatPollClose )
    return;

  QUuid message_uuid;
  QUuid group_uuid;
  if( !readChangeTarget( message, &message_uuid, &group_uuid ) )
    return;

  auto it = m_pendingChangeTicksSinceAttempt.find( message_uuid );
  if( it != m_pendingChangeTicksSinceAttempt.end() && it.value().contains( recipient_id ) )
    it.value()[ recipient_id ] = 0; // the countdown starts when it leaves, not when it was queued
}

void Core::forgetAroundDeletedMessage( const ChatMessage& message, const QList<QUuid>& transfer_peer_uuids )
{
  const QUuid message_uuid = message.messageUuid();
  const VNumber chat_id = message.groupId();

  // The chat list's preview never names a reaction on words that are gone.
  auto reaction_it = m_lastReactionByChatId.find( chat_id );
  if( reaction_it != m_lastReactionByChatId.end() && reaction_it.value().messageUuid == message_uuid )
    m_lastReactionByChatId.erase( reaction_it );
  m_pendingReactionDeliveries.remove( message_uuid );
  forgetOwedVote( message_uuid ); // the poll is gone: nobody is owed a vote on it

  if( m_pinnedMessageByChatId.value( chat_id ) == message_uuid )
    unpinMessage( chat_id );

  // **A completed file stays where it was saved**: it is the user's file
  // on the user's disk. Only a transfer still running, paused or queued
  // ends -- its partial file removed.
  if( message.hasAttachment() )
  {
    for( const QUuid& peer_uuid : transfer_peer_uuids )
      static_cast<void>( cancelFileTransfer( message_uuid, peer_uuid ) );
  }
}

void Core::acknowledgeChange( VNumber sender_id, const QUuid& message_uuid, bool is_delete, const QDateTime& stamp )
{
  acknowledgeAct( sender_id, message_uuid, is_delete ? ChatMessageChangeAckPayload::Kind::Delete : ChatMessageChangeAckPayload::Kind::Edit, stamp );
}

void Core::onChatMessageChangeAckReceived( VNumber sender_user_id, const Message& message )
{
  bool ok = false;
  const ChatMessageChangeAckPayload payload = ChatMessageChangeAckPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }

  // A vote is the local user's act on anyone's poll, owed on its own.
  if( payload.kind() == ChatMessageChangeAckPayload::Kind::Vote )
  {
    const auto vote_it = m_pendingVoteDeliveries.constFind( payload.messageUuid() );
    if( vote_it == m_pendingVoteDeliveries.constEnd() )
      return; // nothing owed for it any more: a repeated answer
    if( !sameStamp( payload.stamp(), vote_it.value().poll().vote( ID_LOCAL_USER ).timestamp ) )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << sender_user_id << "acknowledged an older vote on poll"
                         << qPrintable( payload.messageUuid().toString( QUuid::WithoutBraces ) ) << "-- the current one is still owed";
      return;
    }
    dropOwedVote( payload.messageUuid(), sender_user_id );
    return;
  }

  auto it = m_pendingChangeDeliveries.find( payload.messageUuid() );
  if( it == m_pendingChangeDeliveries.end() )
    return; // nothing owed for it any more: a repeated answer

  // **Only the change still current is settled**: an answer to an edit a
  // later edit or the deletion replaced leaves the newer one owed.
  const ChatMessage& tracked = it.value();
  const ChatMessageChangeAckPayload::Kind current_kind = currentChangeKind( tracked );
  const QDateTime current_stamp = currentChangeStamp( tracked );
  if( payload.kind() != current_kind || !sameStamp( payload.stamp(), current_stamp ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << sender_user_id << "acknowledged an older change of message"
                       << qPrintable( payload.messageUuid().toString( QUuid::WithoutBraces ) ) << "-- the current one is still owed";
    return;
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << changeName( tracked ) << "of message"
                     << qPrintable( payload.messageUuid().toString( QUuid::WithoutBraces ) ) << "applied by user id" << sender_user_id;
  dropOwedChange( payload.messageUuid(), sender_user_id );
}

// The receiver

void Core::onChatMessageChangeReceived( VNumber sender_user_id, const Message& message )
{
  QUuid message_uuid;
  QUuid group_uuid;
  if( !readChangeTarget( message, &message_uuid, &group_uuid ) )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }

  const VNumber chat_id = resolveIncomingChatId( sender_user_id, group_uuid );
  if( chat_id == ID_INVALID )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "discarding a" << qPrintable( Message::typeName( message.type() ) ) << "for an unknown group from user id" << sender_user_id;
    return;
  }

  // Nobody changes a message into a chat they are not in -- a reaction's rule.
  if( !group_uuid.isNull() )
  {
    const Group group = m_groupManager.findGroup( chat_id );
    if( group.isValid() && group.groupType() == Group::CustomGroup && !group.hasUser( sender_user_id ) )
    {
      qCWarning( lcCore ) << qPrintable( objectName() ) << "discarding a" << qPrintable( Message::typeName( message.type() ) ) << "from user id" << sender_user_id
                           << "who is not a member of group id" << chat_id;
      return;
    }
  }

  if( chat_id == ID_DEFAULT_CHAT && !m_userManager.localUser().preferences().participatesInDefaultChat() )
    return; // not in the room: nothing of it is held here

  // An edit, a deletion or a poll's closing is owed until acknowledged: one over a non-contact's pace is sent again.
  if( isOverStrangerPace( sender_user_id, chat_id, SmartStrangerChatPace::Kind::Acked ) )
    return;

  emit receivedChangeLookupRequested( sender_user_id, chat_id, message_uuid, message );
}

void Core::onReceivedChangeLookupCompleted( VNumber sender_user_id, VNumber chat_id, const Message& message, const QList<ChatMessage>& messages )
{
  if( message.type() == Message::Type::ChatPollClose )
  {
    applyReceivedPollClose( sender_user_id, chat_id, message, messages );
    return;
  }

  const bool is_delete = message.type() == Message::Type::ChatMessageDelete;
  bool ok = false;
  const ChatMessageDeletePayload deletion = is_delete ? ChatMessageDeletePayload::fromByteArray( message.data(), &ok ) : ChatMessageDeletePayload();
  const ChatMessageEditPayload edit = is_delete ? ChatMessageEditPayload() : ChatMessageEditPayload::fromByteArray( message.data(), &ok );
  if( !ok )
    return;

  const QUuid message_uuid = is_delete ? deletion.messageUuid() : edit.messageUuid();
  const QDateTime stamp = is_delete ? deletion.deletedAt() : edit.editedAt();
  const bool in_room = chat_id == ID_DEFAULT_CHAT; // best effort there: no answer is waited for
  const auto found = std::ranges::find_if( messages, [ &message_uuid ]( const ChatMessage& candidate ) { return candidate.messageUuid() == message_uuid; } );
  if( found == messages.cend() )
  {
    // Deleted here by the local user: there is nothing to change, and
    // nothing still on its way -- the sender waited for our acknowledgment.
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << sender_user_id << "changed message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) )
                       << "which is not here -- acknowledged, nothing applied";
    if( !in_room )
      acknowledgeChange( sender_user_id, message_uuid, is_delete, stamp );
    return;
  }

  const ChatMessage& stored = *found;
  if( stored.senderId() != sender_user_id || stored.groupId() != chat_id )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "discarding a" << qPrintable( Message::typeName( message.type() ) ) << "from user id" << sender_user_id
                         << "for message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) ) << "of user id" << stored.senderId() << "in chat id" << stored.groupId()
                         << "-- only its sender changes a message, in its own chat";
    return;
  }

  if( is_delete )
  {
    if( !stored.isDeleted() )
      applyReceivedDeletion( stored, stamp, m_chatMessagePlacement.placeChange( m_clockGuard.now(), message.transmissionTime(), stamp, stored.timestamp() ) );
    if( !in_room )
      acknowledgeChange( sender_user_id, message_uuid, true, stamp );
    return;
  }

  // **A deletion beats any edit**; two edits, the later stamp wins; a
  // repeated one is answered again, never applied again.
  if( stored.isDeleted() || ( stored.editedAt().isValid() && stamp <= stored.editedAt() ) )
  {
    if( !in_room )
      acknowledgeChange( sender_user_id, message_uuid, false, stamp );
    return;
  }

  // **Never silence**: an edit left unanswered is owed and sent again for
  // ever. An empty one is refused but answered; one over the limit (a
  // later build's) is cut and kept, as a message is.
  if( edit.text().trimmed().isEmpty() )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing an empty edit from user id" << sender_user_id << "-- answered, the message kept as it was";
    if( !in_room )
      acknowledgeChange( sender_user_id, message_uuid, false, stamp );
    return;
  }
  const QString edit_text = TextRules::cutToChatTextLimit( edit.text() );
  QList<ChatMention> edit_mentions = edit.mentions();
  if( edit_text.size() != edit.text().size() )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "cutting an edit of" << edit.text().size() << "characters from user id" << sender_user_id << "to TextRules::c_maxChatTextLength";
    edit_mentions.removeIf( [ &edit_text ]( const ChatMention& mention ) { return !mention.fitsText( edit_text ); } );
  }

  ChatMessage edited = stored;
  edited.setText( stored.isCode() ? ChatTextFormat::normalizedCode( edit_text ) : edit_text );
  edited.setMentions( {} );
  edited.setMentionsMe( false );
  if( !stored.isCode() ) // the edit keeps the kind: code is never read for mentions
    takeReceivedMentions( edited, edit_mentions );
  edited.setEditedAt( stamp );
  // **Information only**: where the edit falls on our clock, placed as the
  // message was (arrival less the age the sender measured), never before it.
  edited.setChangeShownAt( m_chatMessagePlacement.placeChange( m_clockGuard.now(), message.transmissionTime(), stamp, stored.timestamp() ) );

  // **Never a new notification**: a mention the edit added counts among the
  // unread mentions, no toast.
  int new_mention_count = -1;
  const bool unread = stored.recipientState( ID_LOCAL_USER ) != ReceiptState::Read;
  if( unread && edited.mentionsMe() != stored.mentionsMe() )
  {
    int& count = m_unreadMentionCounts[ chat_id ];
    count = std::max( 0, count + ( edited.mentionsMe() ? 1 : -1 ) );
    new_mention_count = count;
    if( count == 0 )
      m_unreadMentionCounts.remove( chat_id );
  }

  auto last_it = m_lastMessageByChatId.find( chat_id );
  if( last_it != m_lastMessageByChatId.end() && last_it.value().messageUuid() == message_uuid )
  {
    last_it.value().setText( edited.text() );
    last_it.value().setMentions( edited.mentions() );
    last_it.value().setMentionsMe( edited.mentionsMe() );
    last_it.value().setEditedAt( stamp );
    last_it.value().setChangeShownAt( edited.changeShownAt() );
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << sender_user_id << "edited message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) );
  emit chatMessageEdited( chat_id, message_uuid, edited.text(), edited.mentions(), edited.mentionsMe(), stamp, edited.changeShownAt() );
  if( new_mention_count >= 0 )
    emit unreadMentionCountChanged( chat_id, new_mention_count );
  if( !in_room )
    acknowledgeChange( sender_user_id, message_uuid, false, stamp );
}

void Core::applyReceivedDeletion( const ChatMessage& stored, const QDateTime& deleted_at, const QDateTime& change_shown_at )
{
  const QUuid message_uuid = stored.messageUuid();
  const VNumber chat_id = stored.groupId();
  const User sender = m_userManager.findUser( stored.senderId() );
  forgetAroundDeletedMessage( stored, sender.isValid() ? QList<QUuid>{ sender.privateUuid() } : QList<QUuid>() );

  // **Never unread**: there is nothing left to read, and no read receipt
  // is sent for it -- the database marks it read with the deletion.
  int new_unread_count = -1;
  int new_mention_count = -1;
  if( stored.recipientState( ID_LOCAL_USER ) != ReceiptState::Read )
  {
    const auto count_it = m_unreadCounts.find( chat_id );
    if( count_it != m_unreadCounts.end() )
    {
      new_unread_count = std::max( 0, count_it.value() - 1 );
      if( new_unread_count == 0 )
        m_unreadCounts.erase( count_it );
      else
        count_it.value() = new_unread_count;
    }
    const auto mention_it = stored.mentionsMe() ? m_unreadMentionCounts.find( chat_id ) : m_unreadMentionCounts.end();
    if( mention_it != m_unreadMentionCounts.end() )
    {
      new_mention_count = std::max( 0, mention_it.value() - 1 );
      if( new_mention_count == 0 )
        m_unreadMentionCounts.erase( mention_it );
      else
        mention_it.value() = new_mention_count;
    }
  }

  auto last_it = m_lastMessageByChatId.find( chat_id );
  if( last_it != m_lastMessageByChatId.end() && last_it.value().messageUuid() == message_uuid )
  {
    last_it.value().markDeletedForEveryone( deleted_at );
    last_it.value().setChangeShownAt( change_shown_at );
    last_it.value().addRecipient( ID_LOCAL_USER );
    last_it.value().updateRecipientState( ID_LOCAL_USER, ReceiptState::Read, std::max( deleted_at, stored.timestamp() ) );
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << stored.senderId() << "deleted message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) ) << "for everyone";
  emit chatMessageDeleted( chat_id, message_uuid, stored.senderId(), deleted_at, change_shown_at );
  if( new_mention_count >= 0 )
    emit unreadMentionCountChanged( chat_id, new_mention_count );
  if( new_unread_count >= 0 )
    emit unreadCountChanged( chat_id, new_unread_count );
}
