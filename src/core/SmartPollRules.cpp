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

#include "SmartPollRules.h"
#include "ChatFactsSource.h"
#include "TextRules.h"

#include <QSet>

QStringList SmartPollRules::cleanAnswers( const QStringList& answers )
{
  QStringList cleaned;
  for( const QString& answer : answers )
  {
    // Cleaned past the limit, so an answer too long is refused, never cut.
    const QString clean = TextRules::cleanSingleLine( answer, TextRules::c_maxChatTextLength );
    if( !clean.isEmpty() )
      cleaned.append( clean );
  }
  return cleaned;
}

SmartPollRules::Refusal SmartPollRules::createRefusal( VNumber chat_id, const QString& question, const QStringList& answers )
{
  if( chat_id == ID_INVALID || chat_id == ID_LOCAL_USER || chat_id == ID_DEFAULT_CHAT )
    return Refusal::NotHere;
  if( question.trimmed().isEmpty() )
    return Refusal::EmptyQuestion;
  if( TextRules::visibleLength( question.trimmed() ) > c_maxQuestionLength )
    return Refusal::TooLong;
  if( answers.size() < c_minAnswers )
    return Refusal::TooFew;
  if( answers.size() > c_maxAnswers )
    return Refusal::TooMany;

  QSet<QString> seen;
  for( const QString& answer : answers )
  {
    if( TextRules::visibleLength( answer ) > c_maxAnswerLength )
      return Refusal::TooLong;
    const QString key = answer.toCaseFolded();
    if( seen.contains( key ) )
      return Refusal::SameAnswers;
    seen.insert( key );
  }
  return Refusal::None;
}

SmartPollRules::Refusal SmartPollRules::voteRefusal( const ChatMessage& message, bool is_participant, const QList<quint8>& answers )
{
  if( !message.isValid() )
    return Refusal::NotFound;
  if( message.isDeleted() || !message.isPoll() )
    return Refusal::NotPoll;
  if( message.poll().isClosed() )
    return Refusal::Closed;
  if( !is_participant )
    return Refusal::NotMember;
  if( answers.size() > 1 && !message.poll().multipleAnswers() )
    return Refusal::BadAnswer;
  for( quint8 index : answers )
  {
    if( index >= message.poll().answers().size() )
      return Refusal::BadAnswer;
  }
  return Refusal::None;
}

VNumberSet SmartPollRules::electorate( const VNumberSet& participants, VNumber author_id, const VNumberSet& holder_ids, bool holders_known )
{
  if( !holders_known )
    return participants;

  VNumberSet holding = holder_ids;
  holding.add( author_id );
  VNumberSet result = participants;
  result.intersect( holding );
  return result;
}

SmartPollRules::Refusal SmartPollRules::closeRefusal( const ChatMessage& message )
{
  if( !message.isValid() )
    return Refusal::NotFound;
  if( message.isDeleted() || !message.isPoll() )
    return Refusal::NotPoll;
  if( message.senderId() != ID_LOCAL_USER )
    return Refusal::NotAuthor;
  if( message.poll().isClosed() )
    return Refusal::Closed;
  return Refusal::None;
}

bool SmartPollRules::isParticipant( VNumber chat_id, VNumber user_id, const ChatFactsSource& facts )
{
  if( chat_id == ID_INVALID || chat_id == ID_DEFAULT_CHAT || chat_id == ID_LOCAL_USER )
    return false;

  const Group group = facts.findGroup( chat_id );
  if( group.isValid() && group.groupType() == Group::CustomGroup )
    return group.hasUser( user_id );

  // A private chat: its peer and the local user.
  return ( user_id == ID_LOCAL_USER || user_id == chat_id ) && facts.findUser( chat_id ).isValid();
}

VNumberSet SmartPollRules::electorateOf( const ChatMessage& message, const ChatFactsSource& facts )
{
  if( !message.isPoll() )
    return VNumberSet();

  const VNumber chat_id = message.groupId();
  VNumberSet participants;
  const Group group = facts.findGroup( chat_id );
  if( group.isValid() && group.groupType() == Group::CustomGroup )
    participants = group.usersId();
  else if( isParticipant( chat_id, chat_id, facts ) )
    participants = VNumberSet{ ID_LOCAL_USER, chat_id };
  for( VNumber participant_id : participants.toList() )
  {
    if( facts.isLegacyPeer( participant_id ) )
      participants.remove( participant_id ); // BeeBEEP 5 reads the poll as text and never votes
  }

  const ChatPoll& poll = message.poll();
  bool holders_known = poll.holdersKnown();
  VNumberSet holder_ids;
  if( holders_known )
  {
    // Matched from the participants' side: one uuid lookup each, nothing minted.
    const QSet<QUuid> holder_uuids( poll.holderUuids().cbegin(), poll.holderUuids().cend() );
    for( VNumber participant_id : participants )
    {
      const QUuid participant_uuid = participant_id == ID_LOCAL_USER ? facts.localUser().privateUuid() : facts.findUser( participant_id ).privateUuid();
      if( holder_uuids.contains( participant_uuid ) )
        holder_ids.add( participant_id );
    }
  }
  else if( message.senderId() == ID_LOCAL_USER )
  {
    holder_ids = message.recipients(); // our own poll: we know who we sent it to
    holders_known = true;
  }
  return electorate( participants, message.senderId(), holder_ids, holders_known );
}

ChatPoll SmartPollRules::countedPoll( const ChatMessage& message, const ChatFactsSource& facts )
{
  const VNumber chat_id = message.groupId();
  const Group group = facts.findGroup( chat_id );
  const bool chat_known = ( group.isValid() && group.groupType() == Group::CustomGroup ) || isParticipant( chat_id, chat_id, facts );
  return chat_known ? message.poll().countedAmong( electorateOf( message, facts ) ) : message.poll();
}

QString SmartPollRules::refusalWord( Refusal refusal )
{
  switch( refusal )
  {
  case Refusal::None: return QString();
  case Refusal::NotFound: return QStringLiteral( "notFound" );
  case Refusal::NotPoll: return QStringLiteral( "notPoll" );
  case Refusal::Closed: return QStringLiteral( "closed" );
  case Refusal::NotMember: return QStringLiteral( "notMember" );
  case Refusal::BadAnswer: return QStringLiteral( "badAnswer" );
  case Refusal::NotAuthor: return QStringLiteral( "notAuthor" );
  case Refusal::TooMany: return QStringLiteral( "tooMany" );
  case Refusal::TooLong: return QStringLiteral( "tooLong" );
  case Refusal::NotHere: return QStringLiteral( "notHere" );
  case Refusal::TooFew: return QStringLiteral( "tooFew" );
  case Refusal::EmptyQuestion: return QStringLiteral( "emptyQuestion" );
  case Refusal::SameAnswers: return QStringLiteral( "sameAnswers" );
  case Refusal::NumRefusals: break;
  }
  return QString();
}
