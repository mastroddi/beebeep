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


#include "PluginInvitationAnswer.h"

QJsonObject PluginInvitationAnswer::toJsonObject() const
{
  QJsonObject json;
  json["sessionId"] = sessionId.toString( QUuid::WithoutBraces );
  json["answer"] = static_cast<int>( answer );
  json["answeredAt"] = answeredAt.isValid() ? answeredAt.toMSecsSinceEpoch() : qint64( 0 );
  return json;
}

PluginInvitationAnswer PluginInvitationAnswer::fromJsonObject( const QJsonObject& json )
{
  PluginInvitationAnswer answer;
  answer.sessionId = QUuid::fromString( json["sessionId"].toString() );
  const int raw_answer = json["answer"].toInt( static_cast<int>( Answer::Decline ) );
  answer.answer = raw_answer >= 0 && raw_answer < static_cast<int>( Answer::NumAnswers ) ? static_cast<Answer>( raw_answer ) : Answer::Decline;
  const qint64 answered_msecs = json["answeredAt"].toInteger();
  if( answered_msecs != 0 )
    answer.answeredAt = QDateTime::fromMSecsSinceEpoch( answered_msecs );
  return answer;
}

QString PluginInvitationAnswer::answerName( Answer answer )
{
  switch( answer )
  {
  case Answer::Accept: return QStringLiteral( "accept" );
  case Answer::Decline: return QStringLiteral( "decline" );
  case Answer::Busy: return QStringLiteral( "busy" );
  case Answer::Unavailable: return QStringLiteral( "unavailable" );
  case Answer::NoMicrophone: return QStringLiteral( "noMicrophone" );
  case Answer::NumAnswers: break;
  }
  return QString();
}
