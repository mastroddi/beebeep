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


#include "GroupInvitationRecord.h"

namespace
{

constexpr qint64 c_neverMarker = 0;

[[nodiscard]] qint64 toStored( const QDateTime& date_time ) noexcept
{
  return date_time.isValid() ? date_time.toMSecsSinceEpoch() : c_neverMarker;
}

[[nodiscard]] QDateTime fromStored( qint64 msecs )
{
  return msecs == c_neverMarker ? QDateTime() : QDateTime::fromMSecsSinceEpoch( msecs );
}

} // anonymous namespace

QJsonObject GroupInvitationRecord::toJsonObject() const
{
  QJsonObject json;
  json["invitee"] = inviteeUuid.toString( QUuid::WithoutBraces );
  json["invitationId"] = invitationId.toString( QUuid::WithoutBraces );
  json["sentAt"] = toStored( sentAt );
  json["expiresAt"] = toStored( expiresAt );
  json["state"] = static_cast<int>( state );
  return json;
}

GroupInvitationRecord GroupInvitationRecord::fromJsonObject( const QJsonObject& json )
{
  GroupInvitationRecord record;
  record.inviteeUuid = QUuid::fromString( json["invitee"].toString() );
  record.invitationId = QUuid::fromString( json["invitationId"].toString() );
  record.sentAt = fromStored( json["sentAt"].toVariant().toLongLong() );
  record.expiresAt = fromStored( json["expiresAt"].toVariant().toLongLong() );
  const int state = json["state"].toInt( static_cast<int>( State::Withdrawn ) );
  record.state = state >= 0 && state < static_cast<int>( State::NumStates ) ? static_cast<State>( state ) : State::Withdrawn;
  return record;
}

QString GroupInvitationRecord::stateName( State state )
{
  switch( state )
  {
  case State::Pending:   return QStringLiteral( "pending" );
  case State::Accepted:  return QStringLiteral( "accepted" );
  case State::Declined:  return QStringLiteral( "declined" );
  case State::Withdrawn: return QStringLiteral( "withdrawn" );
  case State::Expired:   return QStringLiteral( "expired" );
  case State::NumStates: break;
  }
  return QString();
}
