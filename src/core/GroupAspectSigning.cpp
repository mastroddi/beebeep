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


#include "GroupAspectSigning.h"
#include "WireString.h"
#include "SigningIdentity.h"
#include "SigningLabels.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QIODevice>

#include <algorithm>

namespace
{

/** Same null-as-zero convention as every payload's timestamp. */
constexpr qint64 c_neverModifiedMarker = 0;

[[nodiscard]] qint64 toWire( const QDateTime& date_time ) noexcept
{
  return date_time.isValid() ? date_time.toMSecsSinceEpoch() : c_neverModifiedMarker;
}

/** Sorted by the uuid's RFC 4122 bytes: the order every node computes the same, whatever order it holds the set in. */
[[nodiscard]] QList<QUuid> sortedUuids( QList<QUuid> uuids )
{
  std::ranges::sort( uuids, []( const QUuid& a, const QUuid& b ) { return a.toRfc4122() < b.toRfc4122(); } );
  return uuids;
}

/** The common head of every aspect's bytes, with the stream left open for the value. */
QByteArray head( const QUuid& group_uuid, quint8 aspect, const QDateTime& last_modified, QDataStream& stream, QByteArray& bytes )
{
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream << group_uuid << aspect << toWire( last_modified );
  return bytes;
}

QByteArray head( const QUuid& group_uuid, GroupAspectSigning::Aspect aspect, const QDateTime& last_modified, QDataStream& stream, QByteArray& bytes )
{
  return head( group_uuid, static_cast<quint8>( aspect ), last_modified, stream, bytes );
}

// One numbering: the trailing aspects begin where the four end.
static_assert( static_cast<quint8>( GroupAspectSigning::Aspect::NumAspects ) == GroupAspectSigning::c_firstTrailingAspect,
               "the trailing aspects' ids begin right after the four signed in the middle" );
static_assert( static_cast<quint8>( GroupAspectSigning::TrailingAspect::Rules ) == GroupAspectSigning::c_firstTrailingAspect );

} // anonymous namespace

QByteArray GroupAspectSigning::nameBytes( const QUuid& group_uuid, const QDateTime& last_modified, const QString& name, const QString& color )
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  head( group_uuid, Aspect::Name, last_modified, stream, bytes );
  WireString::writeName( stream, name );
  WireString::writeId( stream, color );
  return bytes;
}

QByteArray GroupAspectSigning::membersBytes( const QUuid& group_uuid, const QDateTime& last_modified, const QList<QUuid>& member_uuids,
                                             const QList<MemberKeys>& member_keys )
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  head( group_uuid, Aspect::Members, last_modified, stream, bytes );
  const QList<QUuid> sorted = sortedUuids( member_uuids );
  stream << static_cast<quint32>( sorted.size() );
  for( const QUuid& uuid : sorted )
  {
    const MemberKeys keys = keysOf( member_keys, uuid );
    stream << uuid << keys.e2ePublicKey << keys.signingPublicKey;
  }
  return bytes;
}

QByteArray GroupAspectSigning::adminsBytes( const QUuid& group_uuid, const QDateTime& last_modified, const QList<QUuid>& admin_uuids )
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  head( group_uuid, Aspect::Admins, last_modified, stream, bytes );
  const QList<QUuid> sorted = sortedUuids( admin_uuids );
  stream << static_cast<quint32>( sorted.size() );
  for( const QUuid& uuid : sorted )
    stream << uuid;
  return bytes;
}

QByteArray GroupAspectSigning::avatarBytes( const QUuid& group_uuid, const QDateTime& last_modified, const QByteArray& thumbnail_png )
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  head( group_uuid, Aspect::Avatar, last_modified, stream, bytes );
  // Computed here, never taken from the payload's own hash field: a
  // forwarder could swap the thumbnail and keep the hash.
  const QByteArray thumbnail_hash = thumbnail_png.isEmpty() ? QByteArray() : QCryptographicHash::hash( thumbnail_png, QCryptographicHash::Sha256 );
  stream << thumbnail_hash;
  return bytes;
}

QByteArray GroupAspectSigning::trailingAspectBytes( const QUuid& group_uuid, quint8 aspect, const QDateTime& last_modified, const QByteArray& value )
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  head( group_uuid, aspect, last_modified, stream, bytes );
  stream << value;
  return bytes;
}

GroupAspectSigning::Signature GroupAspectSigning::sign( const SigningIdentity& signing_identity, const QUuid& signer_uuid, const QByteArray& aspect_bytes )
{
  Signature result;
  QByteArray signature;
  if( signer_uuid.isNull() || !signing_identity.isValid() || !signing_identity.sign( SigningLabels::c_groupAspect, aspect_bytes, signature ) )
    return result;

  result.signerUuid = signer_uuid;
  result.signature = signature;
  return result;
}

bool GroupAspectSigning::verify( const QByteArray& signing_public_key, const QByteArray& aspect_bytes, const Signature& signature )
{
  if( !signature.isSigned() || signing_public_key.isEmpty() )
    return false;
  return SigningIdentity::verify( signing_public_key, SigningLabels::c_groupAspect, aspect_bytes, signature.signature );
}

GroupAspectSigning::MemberKeys GroupAspectSigning::keysOf( const QList<MemberKeys>& member_keys, const QUuid& uuid )
{
  const auto it = std::ranges::find( member_keys, uuid, &MemberKeys::uuid );
  if( it != member_keys.end() )
    return *it;

  MemberKeys none;
  none.uuid = uuid;
  return none;
}
