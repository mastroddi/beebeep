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

#include "ChatPoll.h"

#include <QJsonArray>
#include <QTimeZone>

#include <algorithm>

namespace
{
constexpr qint64 c_noTimestampMarker = 0;
}

bool ChatPoll::setVote( VNumber voter_id, const QList<quint8>& answers, const QDateTime& timestamp )
{
  if( voter_id == ID_INVALID || isClosed() )
    return false;

  auto it = m_votes.find( voter_id );
  if( it != m_votes.end() )
  {
    if( it.value().timestamp.isValid() && timestamp.isValid() && it.value().timestamp > timestamp )
      return false; // an older write: the stored vote is the later intent
    if( it.value().answers == answers && it.value().timestamp == timestamp )
      return false;

    it.value().answers = answers;
    it.value().timestamp = timestamp;
    it.value().pendingRecipientIds.clear(); // a new vote restarts the voter's own bookkeeping
    return true;
  }

  ChatPollVote vote;
  vote.voterId = voter_id;
  vote.answers = answers;
  vote.timestamp = timestamp;
  m_votes.insert( voter_id, vote );
  return true;
}

ChatPollVote ChatPoll::vote( VNumber voter_id ) const
{
  return m_votes.value( voter_id );
}

bool ChatPoll::setVotePendingRecipients( VNumber voter_id, const VNumberSet& pending_recipient_ids )
{
  auto it = m_votes.find( voter_id );
  if( it == m_votes.end() )
    return false;

  it.value().pendingRecipientIds = pending_recipient_ids;
  return true;
}

void ChatPoll::close( const QDateTime& closed_at, const QHash<VNumber, ChatPollVote>& final_votes )
{
  const QHash<VNumber, ChatPollVote> counted = final_votes; // final_votes may be votes() itself: the author closing on its own count
  m_closedAt = closed_at;
  m_votes.clear();
  for( auto it = counted.cbegin(); it != counted.cend(); ++it )
  {
    if( it.key() == ID_INVALID || !it.value().hasAnswers() )
      continue; // a vote taken back is no part of a result
    ChatPollVote vote = it.value();
    vote.voterId = it.key();
    vote.pendingRecipientIds.clear();
    m_votes.insert( it.key(), vote );
  }
}

void ChatPoll::setRecord( const QList<ChatPollElector>& absentees )
{
  m_absentees = absentees;
  m_recordKnown = true;
}

ChatPoll ChatPoll::countedAmong( const VNumberSet& electorate ) const
{
  if( isClosed() )
    return *this;

  ChatPoll counted = *this;
  counted.m_votes.removeIf( [ &electorate ]( QHash<VNumber, ChatPollVote>::iterator it ) { return !electorate.contains( it.key() ); } );
  return counted;
}

QList<int> ChatPoll::counts() const
{
  QList<int> result( m_answers.size(), 0 );
  for( const ChatPollVote& vote : m_votes )
  {
    for( quint8 index : vote.answers )
    {
      if( index < result.size() )
        ++result[ index ];
    }
  }
  return result;
}

int ChatPoll::voterCount() const
{
  return static_cast<int>( std::ranges::count_if( m_votes, []( const ChatPollVote& vote ) { return vote.hasAnswers(); } ) );
}

QList<VNumber> ChatPoll::votersOf( int answer_index ) const
{
  QList<ChatPollVote> chosen;
  for( const ChatPollVote& vote : m_votes )
  {
    if( answer_index >= 0 && answer_index <= 255 && vote.answers.contains( static_cast<quint8>( answer_index ) ) )
      chosen.append( vote );
  }
  // By stamp, then by id: two copies list the same voters in the same order.
  std::ranges::sort( chosen, []( const ChatPollVote& a, const ChatPollVote& b )
  {
    return a.timestamp != b.timestamp ? a.timestamp < b.timestamp : a.voterId < b.voterId;
  } );

  QList<VNumber> voter_ids;
  voter_ids.reserve( chosen.size() );
  for( const ChatPollVote& vote : std::as_const( chosen ) )
    voter_ids.append( vote.voterId );
  return voter_ids;
}

QString ChatPoll::sign()
{
  constexpr char32_t c_barChart = 0x1F4CA;
  return QString::fromUcs4( &c_barChart, 1 );
}

QString ChatPoll::asText( const QString& question, const QStringList& answers )
{
  QString text = sign() + QLatin1Char( ' ' ) + question;
  for( qsizetype i = 0; i < answers.size(); ++i )
    text += QStringLiteral( "\n%1. %2" ).arg( i + 1 ).arg( answers.at( i ) );
  return text;
}

QList<quint8> ChatPoll::normalizedAnswers( const QList<quint8>& answers )
{
  QList<quint8> normalized = answers;
  std::ranges::sort( normalized );
  normalized.erase( std::unique( normalized.begin(), normalized.end() ), normalized.end() );
  return normalized;
}

QJsonObject ChatPoll::toJsonObject() const
{
  QJsonObject json;
  json["answers"] = QJsonArray::fromStringList( m_answers );
  json["multiple"] = m_multipleAnswers;
  if( m_holdersKnown )
  {
    QJsonArray holders_array;
    for( const QUuid& holder_uuid : m_holderUuids )
      holders_array.append( holder_uuid.toString( QUuid::WithoutBraces ) );
    json["holders"] = holders_array;
  }
  if( isClosed() )
    json["closedAt"] = m_closedAt.toMSecsSinceEpoch();

  QJsonArray votes_array;
  for( const ChatPollVote& vote : m_votes )
  {
    QJsonObject vote_obj;
    vote_obj["voter"] = static_cast<VNumberToJson>( vote.voterId );
    QJsonArray answers_array;
    for( quint8 index : vote.answers )
      answers_array.append( static_cast<int>( index ) );
    vote_obj["answers"] = answers_array;
    vote_obj["at"] = vote.timestamp.isValid() ? vote.timestamp.toMSecsSinceEpoch() : c_noTimestampMarker;
    if( !vote.name.isEmpty() )
      vote_obj["name"] = vote.name;
    votes_array.append( vote_obj );
  }
  json["votes"] = votes_array;
  if( m_recordKnown )
  {
    QJsonArray absentees_array;
    for( const ChatPollElector& absentee : m_absentees )
      absentees_array.append( QJsonObject{ { "uuid", absentee.uuid.toString( QUuid::WithoutBraces ) }, { "name", absentee.name } } );
    json["notVoted"] = absentees_array;
  }
  return json;
}

ChatPoll ChatPoll::fromJsonObject( const QJsonObject& json )
{
  ChatPoll poll;
  for( const QJsonValue& value : json["answers"].toArray() )
    poll.m_answers.append( value.toString() );
  poll.m_multipleAnswers = json["multiple"].toBool();
  poll.m_holdersKnown = json.contains( "holders" ); // absent in a row written before it existed
  for( const QJsonValue& value : json["holders"].toArray() )
  {
    const QUuid holder_uuid = QUuid::fromString( value.toString() );
    if( !holder_uuid.isNull() )
      poll.m_holderUuids.append( holder_uuid );
  }
  const qint64 closed_msecs = json["closedAt"].toInteger( c_noTimestampMarker );
  if( closed_msecs != c_noTimestampMarker )
    poll.m_closedAt = QDateTime::fromMSecsSinceEpoch( closed_msecs, QTimeZone::UTC );

  for( const QJsonValue& value : json["votes"].toArray() )
  {
    const QJsonObject vote_obj = value.toObject();
    ChatPollVote vote;
    vote.voterId = static_cast<VNumber>( vote_obj["voter"].toVariant().toULongLong() );
    bool fits = true;
    for( const QJsonValue& index_value : vote_obj["answers"].toArray() )
    {
      const int index = index_value.toInt( -1 );
      fits = fits && index >= 0 && index < poll.m_answers.size();
      if( fits )
        vote.answers.append( static_cast<quint8>( index ) );
    }
    const qint64 at_msecs = vote_obj["at"].toInteger( c_noTimestampMarker );
    if( at_msecs != c_noTimestampMarker )
      vote.timestamp = QDateTime::fromMSecsSinceEpoch( at_msecs, QTimeZone::UTC );
    vote.name = vote_obj["name"].toString();
    if( vote.isValid() && fits )
    {
      vote.answers = normalizedAnswers( vote.answers );
      poll.m_votes.insert( vote.voterId, vote );
    }
  }
  poll.m_recordKnown = json.contains( "notVoted" ); // absent in a row written before the record
  for( const QJsonValue& value : json["notVoted"].toArray() )
  {
    const QJsonObject absentee_obj = value.toObject();
    const ChatPollElector absentee{ QUuid::fromString( absentee_obj["uuid"].toString() ), absentee_obj["name"].toString() };
    if( !absentee.uuid.isNull() )
      poll.m_absentees.append( absentee );
  }
  return poll;
}

bool ChatPoll::operator==( const ChatPoll& other ) const
{
  if( m_answers != other.m_answers || m_multipleAnswers != other.m_multipleAnswers || m_holdersKnown != other.m_holdersKnown || m_holderUuids != other.m_holderUuids
      || m_recordKnown != other.m_recordKnown || m_absentees != other.m_absentees || m_closedAt != other.m_closedAt || m_votes.size() != other.m_votes.size() )
    return false;
  for( auto it = m_votes.cbegin(); it != m_votes.cend(); ++it )
  {
    const auto other_it = other.m_votes.constFind( it.key() );
    if( other_it == other.m_votes.cend() || other_it.value().answers != it.value().answers || other_it.value().timestamp != it.value().timestamp
        || other_it.value().name != it.value().name )
      return false;
  }
  return true;
}
