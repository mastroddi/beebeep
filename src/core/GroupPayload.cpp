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

#include "GroupPayload.h"
#include "WireList.h"
#include "WireString.h"
#include "PngImage.h"
#include "TextRules.h"
#include "WireFlags.h"

#include <QDataStream>
#include <QIODevice>

namespace
{

/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;

/** Same null-as-zero convention as every other *Payload class's optional QDateTime fields. */
constexpr qint64 c_neverModifiedMarker = 0;

qint64 toWireTimestamp( const QDateTime& dt )
{
  return dt.isValid() ? dt.toMSecsSinceEpoch() : c_neverModifiedMarker;
}

QDateTime fromWireTimestamp( qint64 msecs )
{
  return msecs == c_neverModifiedMarker ? QDateTime() : QDateTime::fromMSecsSinceEpoch( msecs );
}

/** Format 3's aspects, in their wire order: the enum's own. */
constexpr int c_aspectCount = static_cast<int>( GroupAspectSigning::Aspect::NumAspects );

/** The fewest bytes a trailing aspect takes: its id, its timestamp, an empty value, a null signer, an empty signature. */
constexpr qsizetype c_minTrailingAspectBytes = 1 + 8 + 4 + 16 + 4;

} // anonymous namespace

const GroupAspectSigning::Signature& GroupPayload::aspectSignature( GroupAspectSigning::Aspect aspect ) const
{
  return m_aspectSignatures[ static_cast<int>( aspect ) ];
}

void GroupPayload::setAspectSignature( GroupAspectSigning::Aspect aspect, const GroupAspectSigning::Signature& signature )
{
  m_aspectSignatures[ static_cast<int>( aspect ) ] = signature;
}

QString GroupPayload::name() const
{
  return m_uuid.isNull() ? m_name : TextRules::groupNameOrFallback( m_name, m_uuid );
}

QByteArray GroupPayload::aspectBytes( GroupAspectSigning::Aspect aspect ) const
{
  switch( aspect )
  {
  case GroupAspectSigning::Aspect::Name:
    return GroupAspectSigning::nameBytes( m_uuid, m_nameLastModified, signedName(), m_color );
  case GroupAspectSigning::Aspect::Members:
    return GroupAspectSigning::membersBytes( m_uuid, m_membersLastModified, m_memberUuids, m_memberKeys );
  case GroupAspectSigning::Aspect::Admins:
    return GroupAspectSigning::adminsBytes( m_uuid, m_adminsLastModified, m_adminUuids );
  case GroupAspectSigning::Aspect::Avatar:
    return GroupAspectSigning::avatarBytes( m_uuid, m_avatarLastModified,
                                            m_avatar.isValid() && m_avatar.isPhoto() ? m_avatar.thumbnailPng() : QByteArray() );
  case GroupAspectSigning::Aspect::NumAspects:
    break;
  }
  return QByteArray();
}

QByteArray GroupPayload::trailingAspectBytes( quint8 aspect ) const
{
  const auto it = m_trailingAspects.constFind( aspect );
  return it == m_trailingAspects.constEnd() ? QByteArray() : it->signedBytes( m_uuid );
}

QByteArray GroupPayload::toByteArray() const
{
  // A reader refuses a list above c_maxMembers: no group a person runs comes near it.
  Q_ASSERT( m_memberUuids.size() <= c_maxMembers && m_adminUuids.size() <= c_maxMembers && m_memberCards.size() <= c_maxMembers );
  // See class comment: only a Photo can actually be sent -- Video/Voice
  // reference a local filePath a remote peer could never resolve.
  const bool has_avatar = m_avatar.isValid() && m_avatar.isPhoto();

  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  stream << c_formatVersion << m_uuid;
  WireString::writeName( stream, signedName() );
  WireString::writeId( stream, m_color );
  stream << toWireTimestamp( m_nameLastModified )
         << m_memberUuids
         << toWireTimestamp( m_membersLastModified )
         << m_adminUuids
         << toWireTimestamp( m_adminsLastModified )
         << toWireTimestamp( m_avatarLastModified )
         << has_avatar;

  if( has_avatar )
  {
    stream << m_avatar.hash() << m_avatar.thumbnailPng();
  }

  // Format 3, appended: the members' keys, one signature per aspect, the
  // members' cards.
  stream << static_cast<quint32>( m_memberKeys.size() );
  for( const GroupAspectSigning::MemberKeys& keys : m_memberKeys )
    stream << keys.uuid << keys.e2ePublicKey << keys.signingPublicKey;
  // Pinned: this loop sits in the middle of the payload, so a fifth aspect
  // here would make every older reader take its signature for the card
  // list and refuse the whole group. A new group field is a trailing
  // aspect, written after the cards with its own signature and timestamp
  // -- never inside an existing aspect's signed bytes, which an older
  // member would compute without it and so fail the admin's signature.
  static_assert( c_aspectCount == 4, "a new group aspect is a trailing aspect, never into this loop" );
  for( int aspect = 0; aspect < c_aspectCount; ++aspect )
    stream << m_aspectSignatures[ aspect ].signerUuid << m_aspectSignatures[ aspect ].signature;
  stream << m_memberCards;

  // Format 4, appended: the trailing aspects, in id order, each verbatim
  // -- the ones this build cannot read too, so a newer admin's word goes
  // on with its own signature. One never set writes nothing.
  QList<GroupTrailingAspect> trailing_aspects;
  for( const GroupTrailingAspect& trailing_aspect : m_trailingAspects )
  {
    if( trailing_aspect.lastModified.isValid() )
      trailing_aspects.append( trailing_aspect );
  }
  stream << static_cast<quint32>( trailing_aspects.size() );
  for( const GroupTrailingAspect& trailing_aspect : trailing_aspects )
  {
    stream << trailing_aspect.aspect << toWireTimestamp( trailing_aspect.lastModified ) << trailing_aspect.value
           << trailing_aspect.signature.signerUuid << trailing_aspect.signature.signature;
  }

  return bytes;
}

GroupPayload GroupPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;

  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return GroupPayload();

  QUuid uuid;
  qint64 name_last_modified_msecs = c_neverModifiedMarker;
  QList<QUuid> member_uuids;
  qint64 members_last_modified_msecs = c_neverModifiedMarker;
  QList<QUuid> admin_uuids;
  qint64 admins_last_modified_msecs = c_neverModifiedMarker;
  qint64 avatar_last_modified_msecs = c_neverModifiedMarker;
  bool has_avatar = false;

  stream >> uuid;
  const QString name = WireString::readName( stream );
  const QString color = WireString::readId( stream );
  // Never stream >> QList on a peer's bytes: see WireList.
  stream >> name_last_modified_msecs;
  member_uuids = WireList::readUuids( stream, c_maxMembers );
  stream >> members_last_modified_msecs;
  admin_uuids = WireList::readUuids( stream, c_maxMembers );
  stream >> admins_last_modified_msecs
         >> avatar_last_modified_msecs;
  has_avatar = WireFlags::readFirstBit( stream ); // the byte's other bits are a later build's: never an avatar that is not there

  if( stream.status() != QDataStream::Ok )
    return GroupPayload();

  GroupPayload payload;
  payload.setUuid( uuid );
  // Shown cleaned (peer data, never refused -- see TextRules); signed, hashed
  // and forwarded as it came. Past the bound neither is kept: the Name
  // aspect then fails its signature and is not applied.
  if( name.toUtf8().size() <= c_maxSignedNameBytes )
  {
    payload.setName( TextRules::cleanName( name ) );
    payload.setSignedName( name );
  }
  payload.setColor( color );
  payload.setNameLastModified( fromWireTimestamp( name_last_modified_msecs ) );
  payload.setMemberUuids( member_uuids );
  payload.setMembersLastModified( fromWireTimestamp( members_last_modified_msecs ) );
  payload.setAdminUuids( admin_uuids );
  payload.setAdminsLastModified( fromWireTimestamp( admins_last_modified_msecs ) );
  payload.setAvatarLastModified( fromWireTimestamp( avatar_last_modified_msecs ) );

  if( has_avatar )
  {
    QByteArray hash;
    QByteArray png_bytes;
    stream >> hash >> png_bytes;

    if( stream.status() != QDataStream::Ok )
      return GroupPayload();

    // Never decoded here: bytes that are not an avatar-sized PNG are
    // dropped (no picture), the rest of the payload still applies.
    if( PngImage::isAcceptableAvatar( png_bytes ) )
      payload.setAvatar( UserMedia::fromPeerPhoto( png_bytes, hash ) );
  }

  quint32 key_count = 0;
  stream >> key_count;
  // Bounded as every other list here, by c_maxMembers, never by the count's
  // word alone; the loop stops at the first entry the stream cannot give.
  if( stream.status() != QDataStream::Ok || key_count > static_cast<quint32>( c_maxMembers ) )
    return GroupPayload();
  QList<GroupAspectSigning::MemberKeys> member_keys;
  member_keys.reserve( static_cast<qsizetype>( key_count ) );
  for( quint32 i = 0; i < key_count; ++i )
  {
    GroupAspectSigning::MemberKeys keys;
    stream >> keys.uuid >> keys.e2ePublicKey >> keys.signingPublicKey;
    if( stream.status() != QDataStream::Ok )
      return GroupPayload();
    member_keys.append( keys );
  }
  for( int aspect = 0; aspect < c_aspectCount; ++aspect ) // four, pinned: see toByteArray()
  {
    GroupAspectSigning::Signature signature;
    stream >> signature.signerUuid >> signature.signature;
    payload.m_aspectSignatures[ aspect ] = signature;
  }
  const QList<QByteArray> cards = WireList::readByteArrays( stream, c_maxMembers );
  if( stream.status() != QDataStream::Ok )
    return GroupPayload();
  payload.setMemberKeys( member_keys );
  payload.setMemberCards( cards );

  quint32 trailing_count = 0;
  stream >> trailing_count;
  // Bounded by what is left, as the key count: no writer makes a list
  // its own bytes cannot hold.
  if( stream.status() != QDataStream::Ok || trailing_count > static_cast<quint32>( bytes.size() / c_minTrailingAspectBytes ) )
    return GroupPayload();
  QMap<quint8, GroupTrailingAspect> trailing_aspects;
  int unknown_aspects = 0;
  for( quint32 i = 0; i < trailing_count; ++i )
  {
    GroupTrailingAspect trailing_aspect;
    qint64 last_modified_msecs = c_neverModifiedMarker;
    stream >> trailing_aspect.aspect >> last_modified_msecs >> trailing_aspect.value
           >> trailing_aspect.signature.signerUuid >> trailing_aspect.signature.signature;
    if( stream.status() != QDataStream::Ok )
      return GroupPayload();
    trailing_aspect.lastModified = fromWireTimestamp( last_modified_msecs );

    // The entry is dropped, never the group: a middle aspect never comes
    // this way, absent is no information, the first of two copies
    // stands, and a value or a count of unknown ids past the limits is
    // nothing a writer of ours makes. The known ones are never crowded out.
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
  payload.setTrailingAspects( trailing_aspects );

  if( ok != nullptr )
    *ok = true;

  return payload;
}

QList<QByteArray> GroupPayload::cardsUnderBudget( const QList<QByteArray>& cards )
{
  // Each card on the wire is its bytes behind a 4-byte length, as QDataStream writes a QByteArray.
  constexpr qint64 c_lengthBytes = 4;
  QList<QByteArray> kept;
  qint64 used = 0;
  for( const QByteArray& card : cards )
  {
    const qint64 card_bytes = card.size() + c_lengthBytes;
    if( used + card_bytes > c_maxMemberCardsBytes )
      continue;
    used += card_bytes;
    kept.append( card );
  }
  return kept;
}
