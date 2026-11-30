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


#include "PluginSession.h"

#include <QJsonArray>

#include <algorithm>

QJsonObject PluginSession::toJsonObject() const
{
  QJsonObject json;
  json["sessionId"] = sessionId.toString( QUuid::WithoutBraces );
  json["pluginId"] = pluginId;
  json["pluginVersion"] = static_cast<qint64>( pluginVersion );
  json["modeId"] = modeId;
  json["chatId"] = chatId.isNull() ? QString() : chatId.toString( QUuid::WithoutBraces );
  json["inviterId"] = inviterId.isNull() ? QString() : inviterId.toString( QUuid::WithoutBraces );
  QJsonArray participants_json;
  for( const QUuid& participant : participants )
    participants_json.append( participant.toString( QUuid::WithoutBraces ) );
  json["participants"] = participants_json;
  QJsonArray invites_json;
  for( const PluginInviteRecord& invite : invites )
    invites_json.append( invite.toJsonObject() );
  json["invites"] = invites_json;
  json["state"] = static_cast<int>( state );
  json["createdAtMsecs"] = createdAtMsecs;
  json["updatedAtMsecs"] = updatedAtMsecs;
  json["startedAtMsecs"] = startedAtMsecs;
  json["endedAtMsecs"] = endedAtMsecs;
  json["persistent"] = persistent;
  json["nextSequence"] = static_cast<qint64>( std::max( nextSequence, sequenceReservedUpTo ) ); // never below a number spent
  return json;
}

PluginSession PluginSession::fromJsonObject( const QJsonObject& json )
{
  PluginSession session;
  session.sessionId = QUuid::fromString( json["sessionId"].toString() );
  session.pluginId = json["pluginId"].toString();
  session.pluginVersion = static_cast<quint32>( json["pluginVersion"].toInteger() );
  session.modeId = json["modeId"].toString();
  session.chatId = QUuid::fromString( json["chatId"].toString() );
  session.inviterId = QUuid::fromString( json["inviterId"].toString() );
  const QJsonArray participants_json = json["participants"].toArray();
  for( const QJsonValue& value : participants_json )
  {
    const QUuid participant = QUuid::fromString( value.toString() );
    if( !participant.isNull() )
      session.participants.append( participant );
  }
  const QJsonArray invites_json = json["invites"].toArray();
  for( const QJsonValue& value : invites_json )
  {
    const PluginInviteRecord invite = PluginInviteRecord::fromJsonObject( value.toObject() );
    if( !invite.userId.isNull() )
      session.invites.append( invite );
  }
  const int raw_state = json["state"].toInt( static_cast<int>( PluginSessionState::Inviting ) );
  session.state = raw_state >= 0 && raw_state < static_cast<int>( PluginSessionState::NumPluginSessionStates )
                    ? static_cast<PluginSessionState>( raw_state ) : PluginSessionState::Ended;
  session.createdAtMsecs = json["createdAtMsecs"].toInteger();
  session.updatedAtMsecs = json["updatedAtMsecs"].toInteger();
  session.startedAtMsecs = json["startedAtMsecs"].toInteger(); // missing: 0, never started for the card
  session.endedAtMsecs = json["endedAtMsecs"].toInteger();
  session.persistent = json["persistent"].toBool( false );
  session.nextSequence = static_cast<quint32>( std::max<qint64>( 1, json["nextSequence"].toInteger( 1 ) ) );
  return session;
}

QString PluginSession::stateName( PluginSessionState state )
{
  switch( state )
  {
  case PluginSessionState::Inviting: return QStringLiteral( "inviting" );
  case PluginSessionState::Active: return QStringLiteral( "active" );
  case PluginSessionState::Suspended: return QStringLiteral( "suspended" );
  case PluginSessionState::Ended: return QStringLiteral( "ended" );
  case PluginSessionState::NumPluginSessionStates: break;
  }
  return QString();
}

PluginInviteRecord* PluginSession::findInvite( const QUuid& user_id )
{
  for( qsizetype i = invites.size() - 1; i >= 0; --i )
  {
    if( invites[ i ].userId == user_id )
      return &invites[ i ];
  }
  return nullptr;
}

const PluginInviteRecord* PluginSession::findInvite( const QUuid& user_id ) const
{
  for( qsizetype i = invites.size() - 1; i >= 0; --i )
  {
    if( invites.at( i ).userId == user_id )
      return &invites.at( i );
  }
  return nullptr;
}
