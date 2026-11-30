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


#include "PluginInviteRecord.h"

QJsonObject PluginInviteRecord::toJsonObject() const
{
  QJsonObject json;
  json["userId"] = userId.toString( QUuid::WithoutBraces );
  json["state"] = static_cast<int>( state );
  json["sentAtMsecs"] = sentAtMsecs;
  json["expiresAtMsecs"] = expiresAtMsecs;
  json["answeredAtMsecs"] = answeredAtMsecs;
  if( !messageUuid.isNull() )
    json["messageUuid"] = messageUuid.toString( QUuid::WithoutBraces );
  return json;
}

PluginInviteRecord PluginInviteRecord::fromJsonObject( const QJsonObject& json )
{
  PluginInviteRecord record;
  record.userId = QUuid::fromString( json["userId"].toString() );
  const int raw_state = json["state"].toInt( static_cast<int>( State::Expired ) );
  record.state = raw_state >= 0 && raw_state < static_cast<int>( State::NumStates ) ? static_cast<State>( raw_state ) : State::Expired;
  record.sentAtMsecs = json["sentAtMsecs"].toInteger();
  record.expiresAtMsecs = json["expiresAtMsecs"].toInteger();
  record.answeredAtMsecs = json["answeredAtMsecs"].toInteger();
  record.messageUuid = QUuid::fromString( json["messageUuid"].toString() );
  return record;
}

QString PluginInviteRecord::stateName( State state )
{
  switch( state )
  {
  case State::Pending: return QStringLiteral( "pending" );
  case State::Accepted: return QStringLiteral( "accepted" );
  case State::Declined: return QStringLiteral( "declined" );
  case State::Busy: return QStringLiteral( "busy" );
  case State::Unavailable: return QStringLiteral( "unavailable" );
  case State::Expired: return QStringLiteral( "expired" );
  case State::Replaced: return QStringLiteral( "replaced" );
  case State::NoMicrophone: return QStringLiteral( "noMicrophone" );
  case State::NumStates: break;
  }
  return QString();
}
