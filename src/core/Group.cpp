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

#include "Group.h"
#include "TextRules.h"

#include <QJsonArray>
#include <QTimeZone>

#include <algorithm>

namespace
{
/** The id of the rules' trailing aspect, read into rules(). */
constexpr quint8 c_rulesAspect = static_cast<quint8>( GroupAspectSigning::TrailingAspect::Rules );

/** Same null-as-zero convention as User's own toJsonObject()/fromJsonObject(). */
constexpr qint64 c_neverModifiedMarker = 0;

qint64 toWireTimestamp( const QDateTime& dt )
{
  return dt.isValid() ? dt.toMSecsSinceEpoch() : c_neverModifiedMarker;
}

QDateTime fromWireTimestamp( qint64 msecs )
{
  return msecs == c_neverModifiedMarker ? QDateTime() : QDateTime::fromMSecsSinceEpoch( msecs );
}

QJsonArray toJsonArray( const VNumberSet& ids )
{
  QJsonArray array;
  for( VNumber id : ids )
    array.append( static_cast<VNumberToJson>( id ) );
  return array;
}

VNumberSet fromJsonArray( const QJsonArray& array )
{
  VNumberSet ids;
  for( const QJsonValue& value : array )
    ids.add( static_cast<VNumber>( value.toVariant().toULongLong() ) );
  return ids;
}

} // anonymous namespace

QString Group::name() const
{
  return m_privateUuid.isNull() ? m_name : TextRules::groupNameOrFallback( m_name, m_privateUuid );
}

Group::Group()
  : m_id( ID_INVALID )
  , m_privateUuid( QString() )
  , m_name( QString() )
  , m_usersId()
  , m_adminsId()
  , m_nameLastModified()
  , m_membersLastModified()
  , m_adminsLastModified()
  , m_groupType( DefaultGroup )
{
}

Group::Group( VNumber group_id, const QUuid& group_private_uuid, const QString& group_name )
  : m_id( group_id )
  , m_privateUuid( group_private_uuid )
  , m_name( group_name )
  , m_usersId()
  , m_adminsId()
  , m_nameLastModified( QDateTime::currentDateTimeUtc() )
  , m_membersLastModified( QDateTime::currentDateTimeUtc() )
  , m_adminsLastModified( QDateTime::currentDateTimeUtc() )
  , m_groupType( CustomGroup )
{
}

void Group::setUsers( const VNumberSet& group_members )
{
  m_usersId = group_members;
  m_usersId.ensureLocalUser();
}

const GroupAspectSigning::Signature& Group::aspectSignature( GroupAspectSigning::Aspect aspect ) const
{
  return m_aspectSignatures[ static_cast<int>( aspect ) ];
}

void Group::setAspectSignature( GroupAspectSigning::Aspect aspect, const GroupAspectSigning::Signature& signature )
{
  m_aspectSignatures[ static_cast<int>( aspect ) ] = signature;
}

GroupTrailingAspect Group::trailingAspect( quint8 aspect ) const
{
  const auto it = m_trailingAspects.constFind( aspect );
  if( it != m_trailingAspects.constEnd() )
    return it.value();

  GroupTrailingAspect none;
  none.aspect = aspect;
  return none;
}

void Group::setTrailingAspect( const GroupTrailingAspect& trailing_aspect )
{
  // One never set is no aspect at all: neither the row nor a snapshot
  // would carry it, so it is not held either.
  if( trailing_aspect.lastModified.isValid() )
    m_trailingAspects.insert( trailing_aspect.aspect, trailing_aspect );
  else
    m_trailingAspects.remove( trailing_aspect.aspect );
  if( trailing_aspect.aspect == c_rulesAspect )
    m_rules = GroupRules::fromByteArray( trailing_aspect.value ); // off for a value that does not read
}

void Group::setTrailingAspects( const QMap<quint8, GroupTrailingAspect>& trailing_aspects )
{
  m_trailingAspects.clear();
  for( const GroupTrailingAspect& trailing_aspect : trailing_aspects )
  {
    if( trailing_aspect.lastModified.isValid() )
      m_trailingAspects.insert( trailing_aspect.aspect, trailing_aspect );
  }
  m_rules = GroupRules::fromByteArray( trailingAspect( c_rulesAspect ).value );
}

int Group::unknownTrailingAspectCount() const
{
  return static_cast<int>( std::ranges::count_if( m_trailingAspects, []( const GroupTrailingAspect& trailing_aspect ) { return !trailing_aspect.isKnown(); } ) );
}

void Group::setRules( const GroupRules& rules, const QDateTime& last_modified )
{
  GroupTrailingAspect rules_aspect = trailingAspect( c_rulesAspect );
  rules_aspect.value = rules.toByteArray( rules_aspect.value );
  rules_aspect.lastModified = last_modified;
  rules_aspect.signature = GroupAspectSigning::Signature();
  setTrailingAspect( rules_aspect );
}

QJsonObject Group::toJsonObject() const
{
  QJsonObject json;
  json["id"] = static_cast<VNumberToJson>( m_id );
  json["uuid"] = m_privateUuid.toString( QUuid::WithoutBraces );
  json["name"] = m_name;
  if( !m_signedName.isEmpty() )
    json["signedName"] = m_signedName;
  json["color"] = m_color;
  json["nameLastModified"] = toWireTimestamp( m_nameLastModified );
  json["members"] = toJsonArray( m_usersId );
  json["membersLastModified"] = toWireTimestamp( m_membersLastModified );
  json["admins"] = toJsonArray( m_adminsId );
  if( m_adminsBeforeJump )
    json["adminsBeforeJump"] = toJsonArray( *m_adminsBeforeJump );
  json["adminsLastModified"] = toWireTimestamp( m_adminsLastModified );

  // What a forwarder must send unchanged. The avatar's is left out with the
  // avatar itself (the class comment above).
  const auto signature_json = [ this ]( GroupAspectSigning::Aspect aspect )
  {
    const GroupAspectSigning::Signature& signature = aspectSignature( aspect );
    QJsonObject object;
    if( signature.isSigned() )
    {
      object["signer"] = signature.signerUuid.toString( QUuid::WithoutBraces );
      object["signature"] = QString::fromLatin1( signature.signature.toBase64() );
    }
    return object;
  };
  json["nameSignature"] = signature_json( GroupAspectSigning::Aspect::Name );
  json["membersSignature"] = signature_json( GroupAspectSigning::Aspect::Members );
  json["adminsSignature"] = signature_json( GroupAspectSigning::Aspect::Admins );
  QJsonArray member_keys;
  for( const GroupAspectSigning::MemberKeys& keys : m_signedMemberKeys )
  {
    member_keys.append( QJsonObject{ { "uuid", keys.uuid.toString( QUuid::WithoutBraces ) },
                                     { "e2ePublicKey", QString::fromLatin1( keys.e2ePublicKey.toBase64() ) },
                                     { "signingPublicKey", QString::fromLatin1( keys.signingPublicKey.toBase64() ) } } );
  }
  json["signedMemberKeys"] = member_keys;

  QJsonArray invitations;
  for( const GroupInvitationRecord& record : m_pendingInvitations )
    invitations.append( record.toJsonObject() );
  json["invitations"] = invitations;
  if( m_joinedByInvitationAt.isValid() )
    json["joinedByInvitationAt"] = m_joinedByInvitationAt.toMSecsSinceEpoch();
  if( m_notMemberNoticeAt.isValid() )
    json["notMemberNoticeAt"] = m_notMemberNoticeAt.toMSecsSinceEpoch();
  if( m_notMemberNoticeSigner != ID_INVALID )
    json["notMemberNoticeSigner"] = static_cast<VNumberToJson>( m_notMemberNoticeSigner );
  if( m_removedByNotice )
    json["removedByNotice"] = true;

  // Verbatim, the ones this build cannot read too: what the group forwards.
  QJsonArray trailing_aspects;
  for( const GroupTrailingAspect& trailing_aspect : m_trailingAspects )
  {
    if( !trailing_aspect.lastModified.isValid() )
      continue;
    QJsonObject object{ { "aspect", trailing_aspect.aspect },
                        { "lastModified", toWireTimestamp( trailing_aspect.lastModified ) },
                        { "value", QString::fromLatin1( trailing_aspect.value.toBase64() ) } };
    if( trailing_aspect.signature.isSigned() )
    {
      object["signer"] = trailing_aspect.signature.signerUuid.toString( QUuid::WithoutBraces );
      object["signature"] = QString::fromLatin1( trailing_aspect.signature.signature.toBase64() );
    }
    trailing_aspects.append( object );
  }
  json["trailingAspects"] = trailing_aspects;
  return json;
}

void Group::fromJsonObject( const QJsonObject& json )
{
  m_id = static_cast<VNumber>( json["id"].toVariant().toULongLong() );
  m_privateUuid = QUuid::fromString( json["uuid"].toString() );
  m_name = json["name"].toString();
  m_signedName = json["signedName"].toString(); // a missing key is its default: the shown name is the signed one
  m_color = json["color"].toString();
  m_nameLastModified = fromWireTimestamp( json["nameLastModified"].toVariant().toLongLong() );
  m_usersId = fromJsonArray( json["members"].toArray() );
  m_membersLastModified = fromWireTimestamp( json["membersLastModified"].toVariant().toLongLong() );
  m_adminsId = fromJsonArray( json["admins"].toArray() );
  m_adminsBeforeJump.reset(); // absent: the admins' stamp never jumped, or the row is older than this; an empty list is a group that had no admin
  if( json.contains( QLatin1StringView( "adminsBeforeJump" ) ) )
    m_adminsBeforeJump = fromJsonArray( json["adminsBeforeJump"].toArray() );
  m_adminsLastModified = fromWireTimestamp( json["adminsLastModified"].toVariant().toLongLong() );

  // Absent in a row saved before it existed: every aspect unsigned.
  const auto signature_from_json = []( const QJsonValue& value )
  {
    const QJsonObject object = value.toObject();
    GroupAspectSigning::Signature signature;
    signature.signerUuid = QUuid::fromString( object["signer"].toString() );
    signature.signature = QByteArray::fromBase64( object["signature"].toString().toLatin1() );
    return signature;
  };
  setAspectSignature( GroupAspectSigning::Aspect::Name, signature_from_json( json["nameSignature"] ) );
  setAspectSignature( GroupAspectSigning::Aspect::Members, signature_from_json( json["membersSignature"] ) );
  setAspectSignature( GroupAspectSigning::Aspect::Admins, signature_from_json( json["adminsSignature"] ) );
  m_signedMemberKeys.clear();
  for( const QJsonValue& value : json["signedMemberKeys"].toArray() )
  {
    const QJsonObject object = value.toObject();
    GroupAspectSigning::MemberKeys keys;
    keys.uuid = QUuid::fromString( object["uuid"].toString() );
    keys.e2ePublicKey = QByteArray::fromBase64( object["e2ePublicKey"].toString().toLatin1() );
    keys.signingPublicKey = QByteArray::fromBase64( object["signingPublicKey"].toString().toLatin1() );
    if( !keys.uuid.isNull() )
      m_signedMemberKeys.append( keys );
  }

  m_pendingInvitations.clear(); // absent in a row saved before it existed: none sent
  for( const QJsonValue& value : json["invitations"].toArray() )
  {
    const GroupInvitationRecord record = GroupInvitationRecord::fromJsonObject( value.toObject() );
    if( !record.invitationId.isNull() )
      m_pendingInvitations.append( record );
  }

  const qint64 joined_msecs = json["joinedByInvitationAt"].toVariant().toLongLong(); // absent in a row saved before it existed, and for a group we did not join by invitation
  m_joinedByInvitationAt = joined_msecs == 0 ? QDateTime() : QDateTime::fromMSecsSinceEpoch( joined_msecs );
  const qint64 notice_msecs = json["notMemberNoticeAt"].toVariant().toLongLong(); // absent: no notice ever taken
  m_notMemberNoticeAt = notice_msecs == 0 ? QDateTime() : QDateTime::fromMSecsSinceEpoch( notice_msecs, QTimeZone::UTC );
  m_notMemberNoticeSigner = static_cast<VNumber>( json["notMemberNoticeSigner"].toVariant().toULongLong() ); // absent: none
  m_removedByNotice = json["removedByNotice"].toBool();
  // Absent in a row saved before they existed: none. A row's "rules" of
  // before, kept by one admin alone and never signed, is not read.
  QMap<quint8, GroupTrailingAspect> trailing_aspects;
  int unknown_aspects = 0;
  for( const QJsonValue& value : json["trailingAspects"].toArray() )
  {
    const QJsonObject object = value.toObject();
    const int aspect = object["aspect"].toInt( -1 );
    if( aspect < 0 || aspect > 255 )
      continue;
    GroupTrailingAspect trailing_aspect;
    trailing_aspect.aspect = static_cast<quint8>( aspect );
    trailing_aspect.lastModified = fromWireTimestamp( object["lastModified"].toVariant().toLongLong() );
    trailing_aspect.value = QByteArray::fromBase64( object["value"].toString().toLatin1() );
    trailing_aspect.signature = signature_from_json( object );
    if( !trailing_aspect.isWellFormed() || trailing_aspects.contains( trailing_aspect.aspect ) )
      continue;
    if( !trailing_aspect.isKnown() )
    {
      if( unknown_aspects >= GroupTrailingAspect::c_maxUnknownAspects )
        continue;
      ++unknown_aspects;
    }
    trailing_aspects.insert( trailing_aspect.aspect, trailing_aspect );
  }
  setTrailingAspects( trailing_aspects );

  // Every persisted row is a CustomGroup by construction -- see this
  // method's own class comment (mirrors GroupPayload's identical "no
  // GroupType on the wire" precedent).
  m_groupType = CustomGroup;

  // Deliberately left at their default-constructed value -- see this
  // method's own class comment: m_avatar, m_avatarLastModified.
}
