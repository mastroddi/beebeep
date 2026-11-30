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

#include "GroupAcceptance.h"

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

QJsonObject GroupAcceptance::toJsonObject() const
{
  QJsonObject json;
  json["groupUuid"] = groupUuid.toString( QUuid::WithoutBraces );
  json["invitationId"] = invitationId.toString( QUuid::WithoutBraces );
  json["inviter"] = inviterUuid.toString( QUuid::WithoutBraces );
  json["answeredAt"] = toStored( answeredAt );
  json["expiresAt"] = toStored( expiresAt );
  return json;
}

GroupAcceptance GroupAcceptance::fromJsonObject( const QJsonObject& json )
{
  GroupAcceptance acceptance;
  acceptance.groupUuid = QUuid::fromString( json["groupUuid"].toString() );
  acceptance.invitationId = QUuid::fromString( json["invitationId"].toString() );
  acceptance.inviterUuid = QUuid::fromString( json["inviter"].toString() );
  acceptance.answeredAt = fromStored( json["answeredAt"].toVariant().toLongLong() );
  acceptance.expiresAt = fromStored( json["expiresAt"].toVariant().toLongLong() );
  return acceptance;
}
