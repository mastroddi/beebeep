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
 * @file CorePoll.cpp
 * @brief Core member implementations for polls: sending one, the local
 * user's vote (owed until acknowledged, retried, re-queued at start), a
 * received vote, and the author's closing on both sides.
 *
 * Split by topic like CoreMessageChange.cpp -- same single Core class,
 * same Core.h. The closing itself rides the change machinery there
 * (carryOutOwnChange()): it is the poll's one change.
 */

#include "Core.h"
#include "CoreChatFactsSource.h"
#include "ChatMessageChangeAckPayload.h"
#include "ChatPollClosePayload.h"
#include "ChatPollVotePayload.h"
#include "LastWriterStamp.h"
#include "Log.h"
#include "TextRules.h"

#include <QDateTime>

#include <algorithm>

namespace
{

/**
 * How many onTickEvent() ticks a vote sent to a recipient may wait for its
 * acknowledgment before retryUnacknowledgedVotes() sends it again to a
 * recipient reachable now -- the change's own interval (about 30 seconds).
 * A receiver that does not hold the poll yet stays silent: this is also
 * how a vote that overtook its poll lands once the poll arrived.
 */
constexpr int c_voteAckRetryIntervalTicks = 30;

} // anonymous namespace

// The author

ChatMessage Core::sendPoll( VNumber chat_id, const QString& question, const QStringList& answers, bool multiple_answers, SmartPollRules::Refusal* out_refusal )
{
  const QString clean_question = question.trimmed();
  const QStringList clean_answers = SmartPollRules::cleanAnswers( answers );
  SmartPollRules::Refusal refusal = SmartPollRules::createRefusal( chat_id, clean_question, clean_answers );

  QUuid group_uuid;
  VNumberSet recipients;
  if( refusal == SmartPollRules::Refusal::None && ( !resolveChatParticipants( chat_id, &group_uuid, &recipients ) || !isPollParticipant( chat_id, ID_LOCAL_USER ) ) )
    refusal = SmartPollRules::Refusal::NotHere;
  if( out_refusal != nullptr )
    *out_refusal = refusal;
  if( refusal != SmartPollRules::Refusal::None )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refusing to send a poll to chat id" << chat_id << "--" << qPrintable( SmartPollRules::refusalWord( refusal ) );
    return ChatMessage();
  }

  ChatPoll poll;
  poll.setAnswers( clean_answers );
  poll.setMultipleAnswers( multiple_answers );
  // **Its holders**: who it goes to, so that every copy knows its electorate.
  QList<QUuid> holder_uuids;
  for( VNumber recipient_id : recipients )
  {
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
    if( isLegacyPeer( recipient_id ) )
      continue; // BeeBEEP 5 reads the poll as text: it holds no poll and never votes
#endif
    const QUuid recipient_uuid = m_userManager.findUser( recipient_id ).privateUuid();
    if( !recipient_uuid.isNull() )
      holder_uuids.append( recipient_uuid );
  }
  poll.setHolders( holder_uuids );

  ChatMessage message;
  message.setMessageUuid( QUuid::createUuid() );
  message.setGroupId( chat_id );
  message.setSenderId( ID_LOCAL_USER );
  message.setText( clean_question );
  message.setTimestamp( m_chatMessagePlacement.placeWritten( chat_id, m_clockGuard.now() ) );
  message.addRecipients( recipients );
  message.setPoll( poll );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "sending a poll of" << clean_answers.size() << "answers to chat id" << chat_id;
  return finishOutgoingChatMessage( message, outgoingChatMessagePayload( message ), recipients );
}

bool Core::isPollParticipant( VNumber chat_id, VNumber user_id ) const
{
  return SmartPollRules::isParticipant( chat_id, user_id, CoreChatFactsSource( *this ) );
}

VNumberSet Core::pollElectorate( const ChatMessage& message ) const
{
  return SmartPollRules::electorateOf( message, CoreChatFactsSource( *this ) );
}

ChatPoll Core::countedPoll( const ChatMessage& message ) const
{
  return SmartPollRules::countedPoll( message, CoreChatFactsSource( *this ) );
}

ChatPollBlock Core::outgoingPollBlock( const ChatPoll& poll ) const
{
  ChatPollBlock block;
  block.answers = poll.answers();
  block.multipleAnswers = poll.multipleAnswers();
  block.holders = poll.holderUuids();
  block.holdersKnown = poll.holdersKnown();
  if( !poll.isClosed() )
    return block; // an open poll's votes travel on their own

  block.closedAt = poll.closedAt();
  block.recordKnown = poll.recordKnown();
  for( const ChatPollVote& vote : poll.votes() )
  {
    if( !vote.hasAnswers() )
      continue;
    const QUuid voter_uuid = vote.voterId == ID_LOCAL_USER ? m_userManager.localUser().privateUuid() : m_userManager.findUser( vote.voterId ).privateUuid();
    if( voter_uuid.isNull() )
      continue;
    block.ballots.append( ChatPollBallot{ voter_uuid, vote.answers } );
    if( block.recordKnown )
      block.electors.append( ChatPollElector{ voter_uuid, vote.name } );
  }
  if( block.recordKnown )
    block.electors.append( poll.absentees() );
  return block;
}

ChatPoll Core::receivedPoll( const ChatPollBlock& block )
{
  ChatPoll poll;
  poll.setAnswers( block.answers );
  poll.setMultipleAnswers( block.multipleAnswers );
  if( block.holdersKnown )
    poll.setHolders( block.holders );
  if( block.closedAt.isValid() )
    poll = closedFromRecord( poll, block.closedAt, block.ballots, block.electors, block.recordKnown );
  return poll;
}

ChatPoll Core::closedFromRecord( const ChatPoll& poll, const QDateTime& closed_at, const QList<ChatPollBallot>& ballots, const QList<ChatPollElector>& electors, bool record_known )
{
  ChatPoll closed = poll;
  closed.close( closed_at, votesFromBallots( ballots, closed, closed_at, record_known ? electors : QList<ChatPollElector>() ) );
  if( !record_known )
    return closed; // a closing before the record: its names are read live

  QSet<QUuid> voter_uuids;
  for( const ChatPollBallot& ballot : ballots )
    voter_uuids.insert( ballot.voterUuid );
  QList<ChatPollElector> absentees;
  for( const ChatPollElector& elector : electors )
  {
    if( !voter_uuids.contains( elector.uuid ) )
      absentees.append( elector ); // kept by uuid and name: someone never met here is never minted
  }
  closed.setRecord( absentees );
  return closed;
}

QHash<VNumber, ChatPollVote> Core::votesFromBallots( const QList<ChatPollBallot>& ballots, const ChatPoll& poll, const QDateTime& stamp, const QList<ChatPollElector>& electors )
{
  QHash<QUuid, QString> names;
  for( const ChatPollElector& elector : electors )
    names.insert( elector.uuid, elector.name );
  QHash<VNumber, ChatPollVote> votes;
  for( const ChatPollBallot& ballot : ballots )
  {
    const QList<quint8> answers = ChatPoll::normalizedAnswers( ballot.answers );
    const bool fits = !answers.isEmpty() && ( poll.multipleAnswers() || answers.size() == 1 )
                      && std::ranges::all_of( answers, [ &poll ]( quint8 index ) { return index < poll.answers().size(); } );
    if( !fits )
      continue; // the author's count as this poll can hold it: a ballot no answer matches counts for nothing

    // **Resolved, never minted**: every real voter is one of the chat's
    // people, held already (the peer of a private chat, a member of a group);
    // a closing names any uuids it likes, and a row each would let it fill
    // the user table. A voter nobody here has counts for nothing.
    const User voter = m_userManager.findUserByUuid( ballot.voterUuid );
    if( !voter.isValid() )
      continue;
    const VNumber voter_id = voter.id();
    votes.insert( voter_id, ChatPollVote{ voter_id, answers, stamp, {}, names.value( ballot.voterUuid ) } );
  }
  return votes;
}

void Core::closePoll( const QUuid& message_uuid )
{
  if( message_uuid.isNull() )
    return;

  emit ownPollCloseLookupRequested( message_uuid );
}

void Core::onOwnPollCloseLookupCompleted( const QUuid& message_uuid, const QList<ChatMessage>& messages )
{
  const auto found = std::ranges::find_if( messages, [ &message_uuid ]( const ChatMessage& candidate ) { return candidate.messageUuid() == message_uuid; } );
  ChatMessage message = found != messages.cend() ? withResidentReceipts( *found ) : ChatMessage();
  const SmartPollRules::Refusal refusal = SmartPollRules::closeRefusal( message );
  if( refusal != SmartPollRules::Refusal::None )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refusing to close poll" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) ) << "--" << qPrintable( SmartPollRules::refusalWord( refusal ) );
    emit chatPollActRefused( message_uuid, true, refusal );
    return;
  }

  // Our own vote still on its way is the newest one we know: the count carries it.
  // Among the electorate: a member out of the chat at the closing is out of its result.
  ChatPoll poll = countedPoll( message );
  const auto vote_it = m_pendingVoteDeliveries.constFind( message_uuid );
  if( vote_it != m_pendingVoteDeliveries.constEnd() )
  {
    const ChatPollVote own_vote = vote_it.value().poll().vote( ID_LOCAL_USER );
    if( own_vote.isValid() )
      static_cast<void>( poll.setVote( ID_LOCAL_USER, own_vote.answers, own_vote.timestamp ) );
  }
  // **The record**: each voter's name and who could vote and did not, as
  // they are now -- what every copy keeps, whoever renames or goes later.
  const auto name_of = [ this ]( VNumber user_id )
  {
    return ( user_id == ID_LOCAL_USER ? m_userManager.localUser() : m_userManager.findUser( user_id ) ).profile().displayName();
  };
  QHash<VNumber, ChatPollVote> named_votes = poll.votes();
  for( auto it = named_votes.begin(); it != named_votes.end(); ++it )
    it.value().name = name_of( it.key() );
  QList<ChatPollElector> absentees;
  for( VNumber user_id : pollElectorate( message ) )
  {
    if( poll.vote( user_id ).hasAnswers() )
      continue;
    const QUuid user_uuid = user_id == ID_LOCAL_USER ? m_userManager.localUser().privateUuid() : m_userManager.findUser( user_id ).privateUuid();
    if( !user_uuid.isNull() )
      absentees.append( ChatPollElector{ user_uuid, name_of( user_id ) } );
  }
  std::ranges::sort( absentees, []( const ChatPollElector& a, const ChatPollElector& b ) { return a.name != b.name ? a.name < b.name : a.uuid < b.uuid; } );

  // Above the poll's own creation: the closing is its last word.
  poll.close( LastWriterStamp::next( m_clockGuard.nowUtc(), message.timestamp() ), named_votes );
  poll.setRecord( absentees );
  message.setPoll( poll );

  forgetOwedVote( message_uuid );
  carryOutOwnChange( message, false );
}

// The voter

void Core::votePoll( const QUuid& message_uuid, const QList<quint8>& answers )
{
  if( message_uuid.isNull() )
    return;

  m_voteLookups[ message_uuid ].append( -1 );
  emit pollVoteLookupRequested( message_uuid, answers );
}

void Core::togglePollAnswer( const QUuid& message_uuid, quint8 answer_index )
{
  if( message_uuid.isNull() )
    return;

  m_voteLookups[ message_uuid ].append( answer_index );
  emit pollVoteLookupRequested( message_uuid, {} );
}

void Core::onPollVoteLookupCompleted( const QUuid& message_uuid, const QList<quint8>& answers, const QList<ChatMessage>& messages )
{
  const auto found = std::ranges::find_if( messages, [ &message_uuid ]( const ChatMessage& candidate ) { return candidate.messageUuid() == message_uuid; } );
  ChatMessage message = found != messages.cend() ? *found : ChatMessage();

  // The look-ups come back in the order they left: this one's kind is the oldest.
  int toggled = -1;
  if( auto lookups_it = m_voteLookups.find( message_uuid ); lookups_it != m_voteLookups.end() )
  {
    toggled = lookups_it.value().takeFirst();
    if( lookups_it.value().isEmpty() )
      m_voteLookups.erase( lookups_it );
  }

  // The vote this run gave last, else the one still on its way, else the stored one.
  const auto own_it = m_ownVotesThisRun.constFind( message_uuid );
  const auto tracked_it = m_pendingVoteDeliveries.constFind( message_uuid );
  const ChatPollVote current = own_it != m_ownVotesThisRun.constEnd() ? own_it.value()
                             : tracked_it != m_pendingVoteDeliveries.constEnd() ? tracked_it.value().poll().vote( ID_LOCAL_USER )
                             : message.poll().vote( ID_LOCAL_USER );
  QList<quint8> wanted = answers;
  if( toggled >= 0 )
  {
    const quint8 index = static_cast<quint8>( toggled );
    wanted = current.answers;
    if( message.poll().multipleAnswers() )
    {
      if( wanted.contains( index ) )
        wanted.removeAll( index );
      else
        wanted.append( index );
    }
    else
      wanted = wanted == QList<quint8>{ index } ? QList<quint8>() : QList<quint8>{ index };
  }
  const QList<quint8> chosen = ChatPoll::normalizedAnswers( wanted );
  const SmartPollRules::Refusal refusal = SmartPollRules::voteRefusal( message, message.isValid() && isPollParticipant( message.groupId(), ID_LOCAL_USER ), chosen );
  if( refusal != SmartPollRules::Refusal::None )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refusing to vote on poll" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) ) << "--" << qPrintable( SmartPollRules::refusalWord( refusal ) );
    emit chatPollActRefused( message_uuid, false, refusal );
    return;
  }

  if( current.answers == chosen && ( current.isValid() || chosen.isEmpty() ) )
    return; // the same choice again, or nothing to take back

  // LastWriterStamp, never the bare clock: a vote left behind under a
  // clock set to 2099 could never be changed again otherwise.
  const QDateTime stamp = LastWriterStamp::next( m_clockGuard.nowUtc(), current.timestamp );
  ChatPoll poll = message.poll();
  if( current.isValid() )
    static_cast<void>( poll.setVote( ID_LOCAL_USER, current.answers, current.timestamp ) );
  static_cast<void>( poll.setVote( ID_LOCAL_USER, chosen, stamp ) );
  m_ownVotesThisRun.insert( message_uuid, poll.vote( ID_LOCAL_USER ) );

  QUuid group_uuid;
  VNumberSet recipients;
  if( !resolveChatParticipants( message.groupId(), &group_uuid, &recipients ) )
    recipients.clear(); // a chat that cannot be resolved now: the vote is still ours to keep
  // **Only who holds the poll**: a member who joined the group after it
  // never will, and a vote owed to them would never be answered.
  recipients.intersect( pollElectorate( message ) );
  recipients.remove( ID_LOCAL_USER );

  purgeQueuedVotes( message_uuid, recipients );
  static_cast<void>( poll.setVotePendingRecipients( ID_LOCAL_USER, recipients ) );
  message.setPoll( poll );
  m_pendingVoteTicksSinceAttempt.remove( message_uuid );
  if( recipients.isEmpty() )
    m_pendingVoteDeliveries.remove( message_uuid );
  else
    m_pendingVoteDeliveries.insert( message_uuid, message );

  qCDebug( lcCore ) << qPrintable( objectName() ) << ( chosen.isEmpty() ? "took back the vote on poll" : "voted on poll" ) << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) )
                     << "-- owed to" << recipients.size() << "recipient(s)";

  emit chatPollVoteChanged( message.groupId(), message_uuid, ID_LOCAL_USER, chosen, stamp );
  emit chatPollVotePendingChanged( message.groupId(), message_uuid, recipients, true );

  // **Last of all**, as a reaction's send: a write to a reachable peer
  // happens inside post(), and its bookkeeping must find the tracking above.
  for( VNumber recipient_id : recipients )
    postOwedVote( message, recipient_id, SmartOutbox::Kind::Fresh );
}

Message Core::voteWireMessage( const ChatMessage& message ) const
{
  const ChatPollVote vote = message.poll().vote( ID_LOCAL_USER );
  return Message( Message::Type::ChatPollVote,
                  ChatPollVotePayload( message.messageUuid(), resolveOutgoingChatUuid( message.groupId() ), vote.answers, vote.timestamp ).toByteArray() );
}

void Core::postOwedVote( const ChatMessage& message, VNumber recipient_id, SmartOutbox::Kind kind )
{
  m_pendingVoteTicksSinceAttempt[ message.messageUuid() ][ recipient_id ] = 0;
  post( recipient_id, voteWireMessage( message ), kind );
}

void Core::purgeQueuedVotes( const QUuid& message_uuid, const VNumberSet& recipient_ids )
{
  for( VNumber recipient_id : recipient_ids )
  {
    m_outbox.removeIf( recipient_id, [ &message_uuid ]( const Message& queued )
    {
      if( queued.type() != Message::Type::ChatPollVote )
        return false;
      bool ok = false;
      return ChatPollVotePayload::fromByteArray( queued.data(), &ok ).messageUuid() == message_uuid && ok;
    } );
  }
}

void Core::dropOwedVote( const QUuid& message_uuid, VNumber recipient_id )
{
  auto it = m_pendingVoteDeliveries.find( message_uuid );
  if( it == m_pendingVoteDeliveries.end() )
    return;

  ChatPoll poll = it.value().poll();
  VNumberSet owed = poll.vote( ID_LOCAL_USER ).pendingRecipientIds;
  if( !owed.remove( recipient_id ) )
    return;

  const VNumber chat_id = it.value().groupId();
  m_pendingVoteTicksSinceAttempt[ message_uuid ].remove( recipient_id );
  if( owed.isEmpty() )
  {
    m_pendingVoteDeliveries.erase( it );
    m_pendingVoteTicksSinceAttempt.remove( message_uuid );
  }
  else
  {
    static_cast<void>( poll.setVotePendingRecipients( ID_LOCAL_USER, owed ) );
    it.value().setPoll( poll );
  }
  emit chatPollVotePendingChanged( chat_id, message_uuid, owed, false );
}

void Core::forgetOwedVote( const QUuid& message_uuid )
{
  const auto it = m_pendingVoteDeliveries.constFind( message_uuid );
  if( it == m_pendingVoteDeliveries.constEnd() )
    return;

  const VNumber chat_id = it.value().groupId();
  purgeQueuedVotes( message_uuid, it.value().poll().vote( ID_LOCAL_USER ).pendingRecipientIds );
  m_pendingVoteDeliveries.remove( message_uuid );
  m_pendingVoteTicksSinceAttempt.remove( message_uuid );
  emit chatPollVotePendingChanged( chat_id, message_uuid, VNumberSet(), false );
}

bool Core::requeuePendingVote( const ChatMessage& chat_message )
{
  const QUuid message_uuid = chat_message.messageUuid();
  const ChatPollVote own_vote = chat_message.poll().vote( ID_LOCAL_USER );
  if( !own_vote.isValid() || own_vote.pendingRecipientIds.isEmpty() || chat_message.poll().isClosed() || m_pendingVoteDeliveries.contains( message_uuid ) )
    return false;

  // A recipient this installation no longer knows can never be reached: pruned, as a reaction's.
  VNumberSet kept;
  for( VNumber recipient_id : own_vote.pendingRecipientIds )
  {
    if( m_userManager.findUser( recipient_id ).isValid() )
      kept.add( recipient_id );
  }

  ChatMessage tracked = chat_message;
  ChatPoll poll = tracked.poll();
  static_cast<void>( poll.setVotePendingRecipients( ID_LOCAL_USER, kept ) );
  tracked.setPoll( poll );
  if( kept.size() != own_vote.pendingRecipientIds.size() )
    emit chatPollVotePendingChanged( chat_message.groupId(), message_uuid, kept, false );
  if( kept.isEmpty() )
    return false;

  m_pendingVoteDeliveries.insert( message_uuid, tracked );
  for( VNumber recipient_id : kept )
    postOwedVote( tracked, recipient_id, SmartOutbox::Kind::Backlog );
  return true;
}

void Core::retryUnacknowledgedVotes()
{
  for( auto message_it = m_pendingVoteTicksSinceAttempt.begin(); message_it != m_pendingVoteTicksSinceAttempt.end(); ++message_it )
  {
    const auto tracked_it = m_pendingVoteDeliveries.constFind( message_it.key() );
    if( tracked_it == m_pendingVoteDeliveries.constEnd() )
      continue;

    for( auto recipient_it = message_it.value().begin(); recipient_it != message_it.value().end(); ++recipient_it )
    {
      if( ++recipient_it.value() < c_voteAckRetryIntervalTicks )
        continue;

      const VNumber recipient_id = recipient_it.key();
      if( m_userManager.findUser( recipient_id ).status() != User::Online && outboxRelayHopFor( recipient_id ) == ID_INVALID )
        continue; // not reachable now: retried once it is

      recipient_it.value() = 0;
      post( recipient_id, voteWireMessage( tracked_it.value() ), SmartOutbox::Kind::Backlog );
      qCDebug( lcCore ) << qPrintable( objectName() ) << "vote on poll" << qPrintable( message_it.key().toString( QUuid::WithoutBraces ) )
                         << "still unacknowledged by user id" << recipient_id << "-- retrying";
    }
  }
}

void Core::markVoteDispatchedIfTracked( VNumber recipient_id, const Message& message )
{
  if( message.type() != Message::Type::ChatPollVote )
    return;

  bool ok = false;
  const ChatPollVotePayload payload = ChatPollVotePayload::fromByteArray( message.data(), &ok );
  if( !ok )
    return;

  auto it = m_pendingVoteTicksSinceAttempt.find( payload.messageUuid() );
  if( it != m_pendingVoteTicksSinceAttempt.end() && it.value().contains( recipient_id ) )
    it.value()[ recipient_id ] = 0; // the countdown starts when it leaves, not when it was queued
}

// The receiver

void Core::onChatPollVoteReceived( VNumber sender_user_id, const Message& message )
{
  bool ok = false;
  const ChatPollVotePayload payload = ChatPollVotePayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }

  const VNumber chat_id = resolveIncomingChatId( sender_user_id, payload.groupUuid() );
  if( chat_id == ID_INVALID || chat_id == ID_DEFAULT_CHAT )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "discarding a ChatPollVote for an unknown group or the room from user id" << sender_user_id;
    return;
  }

  // Nobody votes in a chat they are not in -- a reaction's rule.
  if( !isPollParticipant( chat_id, sender_user_id ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "discarding a ChatPollVote from user id" << sender_user_id << "who is not in chat id" << chat_id;
    return;
  }

  // Owed until acknowledged: one over a non-contact's pace is sent again.
  if( isOverStrangerPace( sender_user_id, chat_id, SmartStrangerChatPace::Kind::Acked ) )
    return;

  emit receivedPollVoteLookupRequested( sender_user_id, chat_id, payload.messageUuid(), message );
}

void Core::onReceivedPollVoteLookupCompleted( VNumber sender_user_id, VNumber chat_id, const Message& message, const QList<ChatMessage>& messages, bool poll_deleted_here )
{
  bool ok = false;
  const ChatPollVotePayload payload = ChatPollVotePayload::fromByteArray( message.data(), &ok );
  if( !ok )
    return;

  const QUuid message_uuid = payload.messageUuid();
  const auto found = std::ranges::find_if( messages, [ &message_uuid ]( const ChatMessage& candidate ) { return candidate.messageUuid() == message_uuid; } );
  if( found == messages.cend() && poll_deleted_here )
  {
    // It will never be here again: the voter has nothing to wait for.
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << sender_user_id << "voted on poll" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) )
                       << "which was deleted here -- acknowledged, not counted";
    acknowledgeAct( sender_user_id, message_uuid, ChatMessageChangeAckPayload::Kind::Vote, payload.timestamp() );
    return;
  }
  if( found == messages.cend() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << sender_user_id << "voted on poll" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) )
                       << "which is not here (yet) -- not acknowledged, the voter sends it again";
    return;
  }

  const ChatMessage& stored = *found;
  if( stored.groupId() != chat_id )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "discarding a vote from user id" << sender_user_id << "naming chat id" << chat_id << "for a message of chat id" << stored.groupId();
    return;
  }

  const QList<quint8> chosen = ChatPoll::normalizedAnswers( payload.answers() );
  const SmartPollRules::Refusal refusal = SmartPollRules::voteRefusal( stored, true, chosen );
  if( refusal != SmartPollRules::Refusal::None )
  {
    // Acknowledged all the same: there is nothing left to wait for.
    qCDebug( lcCore ) << qPrintable( objectName() ) << "not counting a vote from user id" << sender_user_id << "on poll" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) )
                       << "--" << qPrintable( SmartPollRules::refusalWord( refusal ) );
    acknowledgeAct( sender_user_id, message_uuid, ChatMessageChangeAckPayload::Kind::Vote, payload.timestamp() );
    return;
  }

  ChatPoll poll = stored.poll();
  if( poll.setVote( sender_user_id, chosen, payload.timestamp() ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << sender_user_id << ( chosen.isEmpty() ? "took back their vote on poll" : "voted on poll" )
                       << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) );
    emit chatPollVoteChanged( chat_id, message_uuid, sender_user_id, chosen, payload.timestamp() );
  }
  acknowledgeAct( sender_user_id, message_uuid, ChatMessageChangeAckPayload::Kind::Vote, payload.timestamp() );
}

void Core::applyReceivedPollClose( VNumber sender_user_id, VNumber chat_id, const Message& message, const QList<ChatMessage>& messages )
{
  bool ok = false;
  const ChatPollClosePayload closing = ChatPollClosePayload::fromByteArray( message.data(), &ok );
  if( !ok || chat_id == ID_DEFAULT_CHAT )
    return;

  const QUuid message_uuid = closing.messageUuid();
  const auto found = std::ranges::find_if( messages, [ &message_uuid ]( const ChatMessage& candidate ) { return candidate.messageUuid() == message_uuid; } );
  if( found == messages.cend() )
  {
    // Deleted here by the local user: the author waited for our copy's acknowledgment first.
    acknowledgeAct( sender_user_id, message_uuid, ChatMessageChangeAckPayload::Kind::Close, closing.closedAt() );
    return;
  }

  const ChatMessage& stored = *found;
  if( stored.senderId() != sender_user_id || stored.groupId() != chat_id )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "discarding a ChatPollClose from user id" << sender_user_id << "for message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) )
                         << "of user id" << stored.senderId() << "in chat id" << stored.groupId() << "-- only its author closes a poll, in its own chat";
    return;
  }

  // Applied once: a repeat, a deleted poll, a message that is no poll are only answered.
  if( !stored.isDeleted() && stored.isPoll() && !stored.poll().isClosed() )
  {
    const ChatPoll poll = closedFromRecord( stored.poll(), closing.closedAt(), closing.ballots(), closing.electors(), closing.recordKnown() );
    forgetOwedVote( message_uuid ); // in the count, or too late: owed to nobody any more

    auto last_it = m_lastMessageByChatId.find( chat_id );
    if( last_it != m_lastMessageByChatId.end() && last_it.value().messageUuid() == message_uuid )
      last_it.value().setPoll( poll );

    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << sender_user_id << "closed poll" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) )
                       << "with" << poll.voterCount() << "voter(s)";
    emit chatPollClosed( chat_id, message_uuid, poll.closedAt(), poll.votes(), poll.absentees(), poll.recordKnown() );
  }
  acknowledgeAct( sender_user_id, message_uuid, ChatMessageChangeAckPayload::Kind::Close, closing.closedAt() );
}

void Core::acknowledgeAct( VNumber sender_id, const QUuid& message_uuid, ChatMessageChangeAckPayload::Kind kind, const QDateTime& stamp )
{
  const ChatMessageChangeAckPayload ack( message_uuid, kind, stamp );
  post( sender_id, Message( Message::Type::ChatMessageChangeAck, ack.toByteArray() ), SmartOutbox::Kind::Fresh );
}
