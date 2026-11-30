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

#include "GroupInvitationAnswer.h"
#include "SigningIdentity.h"
#include "SigningLabels.h"

#include <QDataStream>
#include <QIODevice>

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

QByteArray GroupInvitationAnswer::joinBytes( const QUuid& group_uuid, const QUuid& invitation_id, const QDateTime& answered_at )
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream << group_uuid << invitation_id << toStored( answered_at );
  return bytes;
}

bool GroupInvitationAnswer::sign( const SigningIdentity& signing_identity )
{
  QByteArray new_signature;
  if( !isValid() || !signing_identity.isValid() || !signing_identity.sign( SigningLabels::c_groupJoin, joinBytes( groupUuid, invitationId, answeredAt ), new_signature ) )
    return false;
  signature = new_signature;
  return true;
}

bool GroupInvitationAnswer::verify( const QByteArray& signing_public_key ) const
{
  if( !isValid() || signing_public_key.isEmpty() || signature.isEmpty() )
    return false;
  return SigningIdentity::verify( signing_public_key, SigningLabels::c_groupJoin, joinBytes( groupUuid, invitationId, answeredAt ), signature );
}

QJsonObject GroupInvitationAnswer::toJsonObject() const
{
  QJsonObject json;
  json["groupUuid"] = groupUuid.toString( QUuid::WithoutBraces );
  json["invitationId"] = invitationId.toString( QUuid::WithoutBraces );
  json["answer"] = static_cast<int>( answer );
  json["answeredAt"] = toStored( answeredAt );
  if( !identityCard.isEmpty() )
    json["identityCard"] = QString::fromLatin1( identityCard.toBase64() );
  if( !signature.isEmpty() )
    json["signature"] = QString::fromLatin1( signature.toBase64() );
  return json;
}

GroupInvitationAnswer GroupInvitationAnswer::fromJsonObject( const QJsonObject& json )
{
  GroupInvitationAnswer answer;
  answer.groupUuid = QUuid::fromString( json["groupUuid"].toString() );
  answer.invitationId = QUuid::fromString( json["invitationId"].toString() );
  const int value = json["answer"].toInt( static_cast<int>( Answer::Decline ) );
  answer.answer = value >= 0 && value < static_cast<int>( Answer::NumAnswers ) ? static_cast<Answer>( value ) : Answer::Decline;
  answer.answeredAt = fromStored( json["answeredAt"].toVariant().toLongLong() );
  answer.identityCard = QByteArray::fromBase64( json["identityCard"].toString().toLatin1() );
  answer.signature = QByteArray::fromBase64( json["signature"].toString().toLatin1() );
  return answer;
}

QString GroupInvitationAnswer::answerName( Answer answer )
{
  switch( answer )
  {
  case Answer::Accept:        return QStringLiteral( "accept" );
  case Answer::Decline:       return QStringLiteral( "decline" );
  case Answer::NoLongerValid: return QStringLiteral( "noLongerValid" );
  case Answer::NumAnswers:    break;
  }
  return QString();
}
