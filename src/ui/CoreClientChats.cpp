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


#include "CoreClient.h"

#include "Core.h"

void CoreClient::relayChats()
{
  constexpr CorePublisher::Domain c_domain = CorePublisher::Domain::Chats;
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::chatMutedChanged, [ this ]( VNumber chat_id, bool muted ) { emit chatMutedChanged( chat_id, muted ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::chatArchivedChanged, [ this ]( VNumber chat_id, bool archived ) { emit chatArchivedChanged( chat_id, archived ); } );
  // Pictured, the three busiest: their listeners catch up from a picture -- ChatListModel and ChatMessageListModel from
  // the state, NotificationController by deriving each chat's notice once.
  m_relays << m_publisher.relay( CorePublisher::Replay::Pictured, c_domain, &m_core, &Core::unreadCountChanged, [ this ]( VNumber chat_id, int unread_count ) { emit unreadCountChanged( chat_id, unread_count ); } );
  m_relays << m_publisher.relay( CorePublisher::Replay::Pictured, c_domain, &m_core, &Core::unreadMentionCountChanged, [ this ]( VNumber chat_id, int unread_mention_count )
  {
    emit unreadMentionCountChanged( chat_id, unread_mention_count );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::waitingMessagesChanged, [ this ]( VNumber chat_id ) { emit waitingMessagesChanged( chat_id ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::chatDraftChanged, [ this ]( VNumber chat_id ) { emit chatDraftChanged( chat_id ); } );
  m_relays << m_publisher.relay( CorePublisher::Replay::Pictured, c_domain, &m_core, &Core::chatMessageAdded, [ this ]( const ChatMessage& message ) { emit chatMessageAdded( message ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::chatMessageReactionChanged,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, VNumber message_sender_id, VNumber reactor_id, const QString& emoji, bool is_removal, const QDateTime& at )
  {
    emit chatMessageReactionChanged( chat_id, message_uuid, message_sender_id, reactor_id, emoji, is_removal, at );
  } );
  // Pictured, the changes of a message that only move forward -- an edit (the sender's stamp), a receipt, our own read
  // marks: ChatListModel reads its previews from the state, ChatMessageListModel merges its rows from the newest
  // messages it asks again. The rest of a message's changes stay Kept: a deletion and a reaction mean something to the
  // person (their notices), a star or a vote is a toggle no merge could order.
  m_relays << m_publisher.relay( CorePublisher::Replay::Pictured, c_domain, &m_core, &Core::chatMessageEdited,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, const QString& text, const QList<ChatMention>& mentions, bool mentions_me, const QDateTime& edited_at, const QDateTime& change_shown_at )
  {
    emit chatMessageEdited( chat_id, message_uuid, text, mentions, mentions_me, edited_at, change_shown_at );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::chatMessageDeleted,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, VNumber sender_id, const QDateTime& deleted_at, const QDateTime& change_shown_at )
  {
    emit chatMessageDeleted( chat_id, message_uuid, sender_id, deleted_at, change_shown_at );
  } );
  m_relays << m_publisher.relay( CorePublisher::Replay::Pictured, c_domain, &m_core, &Core::chatMessageReceiptChanged,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, VNumber recipient_id, ChatMessage::ReceiptState state, const QDateTime& at, ChatMessageReceiptReason reason,
              const ChatMessageReceiptSummary& summary )
  {
    emit chatMessageReceiptChanged( chat_id, message_uuid, recipient_id, state, at, reason, summary );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::chatCleared, [ this ]( VNumber chat_id ) { emit chatCleared( chat_id ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::chatMessagesExpired, [ this ]( VNumber chat_id, const QList<QUuid>& message_uuids ) { emit chatMessagesExpired( chat_id, message_uuids ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::keepMessagesRulesChanged, [ this ]() { emit keepMessagesRulesChanged(); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::dueMessagesCounted, [ this ]( const QUuid& request_id, qint64 count ) { emit dueMessagesCounted( request_id, count ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::chatMerged, [ this ]( VNumber from_chat_id, VNumber to_chat_id ) { emit chatMerged( from_chat_id, to_chat_id ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::chatHistoryLoaded, [ this ]( const QUuid& request_id, const QList<ChatMessage>& messages )
  {
    emit chatHistoryLoaded( request_id, messages );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::chatSystemLineAdded, [ this ]( const ChatMessage& line ) { emit chatSystemLineAdded( line ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::groupAcceptancePersistRequested, [ this ]( const GroupAcceptance& acceptance )
  {
    emit groupAcceptancePersistRequested( acceptance );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::groupAcceptanceRemovalRequested, [ this ]( const QUuid& group_uuid ) { emit groupAcceptanceRemovalRequested( group_uuid ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::chatSearchFound, [ this ]( const QUuid& request_id, const QList<QUuid>& message_uuids )
  {
    emit chatSearchFound( request_id, message_uuids );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::chatSearchFinished, [ this ]( const QUuid& request_id ) { emit chatSearchFinished( request_id ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::pinnedMessageChanged, [ this ]( VNumber chat_id, const QUuid& message_uuid ) { emit pinnedMessageChanged( chat_id, message_uuid ); } );
  // Pictured: who types is in the state, read again at a picture (ChatMessageListModel).
  m_relays << m_publisher.relay( CorePublisher::Replay::Pictured, c_domain, &m_core, &Core::typingStateChanged, [ this ]( VNumber chat_id, VNumber sender_id, ChatActivity activity )
  {
    emit typingStateChanged( chat_id, sender_id, activity );
  } );
  m_relays << m_publisher.relay( CorePublisher::Replay::Pictured, c_domain, &m_core, &Core::chatMessagesMarkedRead, [ this ]( VNumber chat_id, const QList<QUuid>& message_uuids, const QDateTime& at )
  {
    emit chatMessagesMarkedRead( chat_id, message_uuids, at );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::chatMessageRecipientsWithdrawn,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, const VNumberSet& recipient_ids, ChatMessageWithdrawalReason reason )
  {
    emit chatMessageRecipientsWithdrawn( chat_id, message_uuid, recipient_ids, reason );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::chatPollVoteChanged,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, VNumber voter_id, const QList<quint8>& answers, const QDateTime& at )
  {
    emit chatPollVoteChanged( chat_id, message_uuid, voter_id, answers, at );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::chatPollClosed,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, const QDateTime& closed_at, const QHash<VNumber, ChatPollVote>& final_votes, const QList<ChatPollElector>& absentees,
              bool record_known )
  {
    emit chatPollClosed( chat_id, message_uuid, closed_at, final_votes, absentees, record_known );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::chatMessageReactionPendingChanged,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, const VNumberSet& recipient_ids, bool is_removal, bool starts_waiting )
  {
    emit chatMessageReactionPendingChanged( chat_id, message_uuid, recipient_ids, is_removal, starts_waiting );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::chatMessageStarredChanged, [ this ]( VNumber chat_id, const QUuid& message_uuid, bool starred )
  {
    emit chatMessageStarredChanged( chat_id, message_uuid, starred );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::messageDeleteRequested, [ this ]( const QUuid& message_uuid ) { emit messageDeleteRequested( message_uuid ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::chatMessageChangeMissedLegacyPeers,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, const VNumberSet& legacy_peer_ids, bool is_delete )
  {
    emit chatMessageChangeMissedLegacyPeers( chat_id, message_uuid, legacy_peer_ids, is_delete );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::chatMessageVoicePlayed, [ this ]( VNumber chat_id, const QUuid& message_uuid ) { emit chatMessageVoicePlayed( chat_id, message_uuid ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::chatMessageVoiceConverted, [ this ]( const QUuid& message_uuid, const ChatMessageAttachment& converted )
  {
    emit chatMessageVoiceConverted( message_uuid, converted );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::chatMessageCallLengthWritten, [ this ]( VNumber chat_id, const QUuid& message_uuid, qint64 msecs ) { emit chatMessageCallLengthWritten( chat_id, message_uuid, msecs ); } );
}

void CoreClient::setChatMuted( VNumber chat_id, bool muted )
{
  postChanging( CorePublisher::Domain::Chats, [ chat_id, muted ]( Core& core ) { core.setChatMuted( chat_id, muted ); } );
}

void CoreClient::setChatArchived( VNumber chat_id, bool archived )
{
  postChanging( CorePublisher::Domain::Chats, [ chat_id, archived ]( Core& core ) { (void)core.setChatArchived( chat_id, archived ); } );
}

void CoreClient::clearChat( VNumber chat_id )
{
  postChanging( CorePublisher::Domain::Chats, [ chat_id ]( Core& core ) { (void)core.clearChat( chat_id ); } );
}

void CoreClient::setKeepMessagesRule( MessageRetention::Rule rule )
{
  postChanging( CorePublisher::Domain::Chats, [ rule ]( Core& core ) { core.setKeepMessagesRule( rule, true ); } );
}

void CoreClient::setChatKeepMessagesRule( VNumber chat_id, std::optional<MessageRetention::Rule> rule )
{
  postChanging( CorePublisher::Domain::Chats, [ chat_id, rule ]( Core& core ) { core.setChatKeepMessagesRule( chat_id, rule, true ); } );
}

QUuid CoreClient::requestDueMessagesCount( VNumber chat_id, MessageRetention::Rule rule )
{
  const QUuid request_id = QUuid::createUuid();
  post( [ chat_id, rule, request_id ]( Core& core ) { static_cast<void>( core.requestDueMessagesCount( chat_id, rule, request_id ) ); } );
  return request_id;
}

void CoreClient::setChatDraft( VNumber chat_id, const QString& text, const QUuid& reply_to )
{
  ChatDraft draft;
  draft.chatId = chat_id;
  draft.text = text;
  draft.replyTo = reply_to;
  keepDraftUntilPublished( draft, [ chat_id, text, reply_to ]( Core& core ) { core.setChatDraft( chat_id, text, reply_to ); } );
}

void CoreClient::keepDraftUntilPublished( const ChatDraft& draft, std::function<void( Core& )> change )
{
  const quint64 write = ++m_draftWrites;
  m_draftsOnTheirWay.insert( draft.chatId, { draft, write } );
  // The answer comes after the state that holds the change.
  askChanging<bool>( CorePublisher::Domain::Chats, [ change = std::move( change ) ]( Core& core )
  {
    change( core );
    return true;
  }, this, [ this, chat_id = draft.chatId, write ]( bool )
  {
    const auto it = m_draftsOnTheirWay.constFind( chat_id );
    if( it != m_draftsOnTheirWay.constEnd() && it->write == write )
      m_draftsOnTheirWay.erase( it );
  } );
}

ChatDraft CoreClient::chatDraft( VNumber chat_id ) const
{
  const auto it = m_draftsOnTheirWay.constFind( chat_id );
  return it != m_draftsOnTheirWay.constEnd() ? it->draft : state().chats().chatDraft( chat_id );
}

void CoreClient::setChatDraftText( VNumber chat_id, const QString& text )
{
  ChatDraft draft = chatDraft( chat_id );
  draft.chatId = chat_id;
  draft.text = text;
  keepDraftUntilPublished( draft, [ chat_id, text ]( Core& core ) { core.setChatDraft( chat_id, text, core.chatDraft( chat_id ).replyTo ); } );
}

void CoreClient::flushChatDraft( VNumber chat_id )
{
  postChanging( CorePublisher::Domain::Chats, [ chat_id ]( Core& core ) { core.flushChatDraft( chat_id ); } );
}

void CoreClient::markMessageRead( VNumber chat_id, const QUuid& message_uuid )
{
  postChanging( CorePublisher::Domain::Chats, [ chat_id, message_uuid ]( Core& core ) { core.markMessageRead( chat_id, message_uuid ); } );
}

void CoreClient::markChatRead( VNumber chat_id )
{
  postChanging( CorePublisher::Domain::Chats, [ chat_id ]( Core& core ) { core.markChatRead( chat_id ); } );
}

void CoreClient::sendChatMessageAgain( const QUuid& message_uuid )
{
  postChanging( CorePublisher::Domain::Chats, [ message_uuid ]( Core& core ) { core.sendChatMessageAgain( message_uuid ); } );
}

void CoreClient::editChatMessage( const QUuid& message_uuid, const QString& text, const QList<QUuid>& mention_hints )
{
  postChanging( CorePublisher::Domain::Chats, [ message_uuid, text, mention_hints ]( Core& core ) { core.editChatMessage( message_uuid, text, mention_hints ); } );
}

void CoreClient::deleteChatMessageForEveryone( const QUuid& message_uuid )
{
  postChanging( CorePublisher::Domain::Chats, [ message_uuid ]( Core& core ) { core.deleteChatMessageForEveryone( message_uuid ); } );
}

void CoreClient::forwardChatMessages( VNumber chat_id, const QList<ChatForwardItem>& items )
{
  postChanging( CorePublisher::Domain::Chats, [ chat_id, items ]( Core& core ) { (void)core.forwardChatMessages( chat_id, items ); } );
}

void CoreClient::setMessageStarred( VNumber chat_id, const QUuid& message_uuid, bool starred )
{
  postChanging( CorePublisher::Domain::Chats, [ chat_id, message_uuid, starred ]( Core& core ) { core.setMessageStarred( chat_id, message_uuid, starred ); } );
}

void CoreClient::markVoicePlayed( VNumber chat_id, const QUuid& message_uuid )
{
  postChanging( CorePublisher::Domain::Chats, [ chat_id, message_uuid ]( Core& core ) { core.markVoicePlayed( chat_id, message_uuid ); } );
}

void CoreClient::deleteMessageForMe( const QUuid& message_uuid )
{
  postChanging( CorePublisher::Domain::Chats, [ message_uuid ]( Core& core ) { core.deleteMessageForMe( message_uuid ); } );
}

void CoreClient::hidePublicSender( const QByteArray& sender_key )
{
  post( [ sender_key ]( Core& core ) { core.hidePublicSender( sender_key ); } );
}

void CoreClient::blockVenue( const QByteArray& venue_key, const QString& name )
{
  postChanging( CorePublisher::Domain::Settings, [ venue_key, name ]( Core& core ) { (void)core.blockVenue( venue_key, name ); } );
}

void CoreClient::unpinMessage( VNumber chat_id )
{
  postChanging( CorePublisher::Domain::Chats, [ chat_id ]( Core& core ) { core.unpinMessage( chat_id ); } );
}

void CoreClient::toggleMessagePinned( VNumber chat_id, const QUuid& message_uuid )
{
  postChanging( CorePublisher::Domain::Chats, [ chat_id, message_uuid ]( Core& core )
  {
    if( core.pinnedMessageUuid( chat_id ) == message_uuid )
      core.unpinMessage( chat_id );
    else
      core.pinMessage( chat_id, message_uuid );
  } );
}

void CoreClient::sendChatMessageReaction( const QUuid& message_uuid, const QString& emoji )
{
  postChanging( CorePublisher::Domain::Chats, [ message_uuid, emoji ]( Core& core ) { core.sendChatMessageReaction( message_uuid, emoji ); } );
}

void CoreClient::sendTypingIndicator( VNumber chat_id, ChatActivity activity )
{
  post( [ chat_id, activity ]( Core& core ) { core.sendTypingIndicator( chat_id, activity ); } ); // the local user's own activity: nothing of the state
}

void CoreClient::togglePollAnswer( const QUuid& message_uuid, quint8 answer_index )
{
  postChanging( CorePublisher::Domain::Chats, [ message_uuid, answer_index ]( Core& core ) { core.togglePollAnswer( message_uuid, answer_index ); } );
}

void CoreClient::closePoll( const QUuid& message_uuid )
{
  postChanging( CorePublisher::Domain::Chats, [ message_uuid ]( Core& core ) { core.closePoll( message_uuid ); } );
}

QUuid CoreClient::requestChatHistory( VNumber chat_id, VNumber oldest_message_id, int limit )
{
  if( !Core::takesChatHistoryRequest( chat_id ) )
    return QUuid();
  const QUuid request_id = QUuid::createUuid();
  post( [ chat_id, oldest_message_id, limit, request_id ]( Core& core ) { (void)core.requestChatHistory( chat_id, oldest_message_id, limit, request_id ); } );
  return request_id;
}

QUuid CoreClient::requestChatHistoryUntil( VNumber chat_id, VNumber oldest_message_id, const QUuid& message_uuid )
{
  if( !Core::takesChatHistoryUntilRequest( chat_id, message_uuid ) )
    return QUuid();
  const QUuid request_id = QUuid::createUuid();
  post( [ chat_id, oldest_message_id, message_uuid, request_id ]( Core& core ) { (void)core.requestChatHistoryUntil( chat_id, oldest_message_id, message_uuid, request_id ); } );
  return request_id;
}

QUuid CoreClient::requestChatSearch( VNumber chat_id, const ChatTextSearch& search, VNumber before_message_id )
{
  if( !Core::takesChatSearchRequest( chat_id, search ) )
    return QUuid();
  const QUuid request_id = QUuid::createUuid();
  post( [ chat_id, search, before_message_id, request_id ]( Core& core ) { (void)core.requestChatSearch( chat_id, search, before_message_id, request_id ); } );
  return request_id;
}

void CoreClient::cancelChatSearch( const QUuid& request_id )
{
  post( [ request_id ]( Core& core ) { core.cancelChatSearch( request_id ); } );
}

void CoreClient::sendChatMessage( VNumber chat_id, const QString& text, const QUuid& reply_to_message_uuid, VNumber reply_to_sender_id,
                                  const QString& reply_to_text_excerpt, const ChatMessageAttachment& reply_to_attachment, const QList<QUuid>& mention_hints,
                                  QObject* context, std::function<void( std::optional<DefaultChatRefusal> )> then )
{
  askChanging<std::optional<DefaultChatRefusal>>( CorePublisher::Domain::Chats,
    [ chat_id, text, reply_to_message_uuid, reply_to_sender_id, reply_to_text_excerpt, reply_to_attachment, mention_hints ]( Core& core ) -> std::optional<DefaultChatRefusal>
  {
    if( core.sendChatMessage( chat_id, text, reply_to_message_uuid, reply_to_sender_id, reply_to_text_excerpt, reply_to_attachment, QDateTime(), mention_hints ).isValid() )
      return std::nullopt;
    return core.lastDefaultChatRefusal();
  }, context, std::move( then ) );
}

void CoreClient::sendPresetMessage( VNumber chat_id, VNumber preset_id, QObject* context, std::function<void( std::optional<DefaultChatRefusal> )> then )
{
  askChanging<std::optional<DefaultChatRefusal>>( CorePublisher::Domain::Chats, [ chat_id, preset_id ]( Core& core ) -> std::optional<DefaultChatRefusal>
  {
    if( core.sendPresetMessage( chat_id, preset_id ).isValid() )
      return std::nullopt;
    return core.lastDefaultChatRefusal();
  }, context, std::move( then ) );
}

void CoreClient::sendCode( VNumber chat_id, const QString& code, const QString& language, QObject* context, std::function<void( std::optional<DefaultChatRefusal> )> then )
{
  askChanging<std::optional<DefaultChatRefusal>>( CorePublisher::Domain::Chats, [ chat_id, code, language ]( Core& core ) -> std::optional<DefaultChatRefusal>
  {
    if( core.sendCode( chat_id, code, language ).isValid() )
      return std::nullopt;
    return core.lastDefaultChatRefusal();
  }, context, std::move( then ) );
}

void CoreClient::sendPoll( VNumber chat_id, const QString& question, const QStringList& answers, bool multiple_answers, QObject* context,
                           std::function<void( std::optional<SmartPollRules::Refusal> )> then )
{
  askChanging<std::optional<SmartPollRules::Refusal>>( CorePublisher::Domain::Chats,
    [ chat_id, question, answers, multiple_answers ]( Core& core ) -> std::optional<SmartPollRules::Refusal>
  {
    SmartPollRules::Refusal refusal = SmartPollRules::Refusal::None;
    if( core.sendPoll( chat_id, question, answers, multiple_answers, &refusal ).isValid() )
      return std::nullopt;
    return refusal;
  }, context, std::move( then ) );
}

void CoreClient::askWaitingMessagesIn( VNumber chat_id, QObject* context, std::function<void( WaitingMessages )> then )
{
  ask<WaitingMessages>( [ chat_id ]( Core& core ) { return core.waitingMessagesIn( chat_id ); }, context, std::move( then ) );
}

void CoreClient::answerGroupInvitation( VNumber inviter_id, const GroupInvitation& invitation, bool accept, QObject* context, std::function<void( bool )> then )
{
  askChanging<bool>( CorePublisher::Domain::Chats, [ inviter_id, invitation, accept ]( Core& core )
  {
    return core.answerGroupInvitation( inviter_id, invitation, accept ).isValid();
  }, context, std::move( then ) );
}
