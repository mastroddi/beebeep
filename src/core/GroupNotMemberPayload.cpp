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

#include "GroupNotMemberPayload.h"
#include "SigningIdentity.h"
#include "SigningLabels.h"

#include <QDataStream>
#include <QIODevice>
#include <QTimeZone>

namespace
{

/** The format this build writes. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: a newer one only appends fields. */
constexpr quint8 c_oldestReadableVersion = 1;

/** A stamp of 0 on the wire: none. */
constexpr qint64 c_noStamp = 0;

/** An Ed25519 signature's size: a longer one is never kept. */
constexpr qsizetype c_signatureBytes = 64;

void prepare( QDataStream& stream )
{
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
}

} // anonymous namespace

GroupNotMemberPayload::GroupNotMemberPayload( const QUuid& group_uuid, const QUuid& removed_uuid, const QDateTime& stamp, const QUuid& signer_uuid,
                                              const SigningIdentity& signing_identity )
  : m_groupUuid( group_uuid ), m_removedUuid( removed_uuid ), m_stamp( stamp ), m_signerUuid( signer_uuid )
{
  QByteArray signature;
  if( !signer_uuid.isNull() && signing_identity.isValid() && signing_identity.sign( SigningLabels::c_groupNotMember, signedBytes(), signature ) )
    m_signature = signature;
}

QByteArray GroupNotMemberPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  prepare( stream );
  stream << c_formatVersion << m_groupUuid << m_removedUuid << ( m_stamp.isValid() ? m_stamp.toMSecsSinceEpoch() : c_noStamp )
         << m_signerUuid << m_signature;
  return bytes;
}

GroupNotMemberPayload GroupNotMemberPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  prepare( stream );
  quint8 version = 0;
  stream >> version;
  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return GroupNotMemberPayload();

  GroupNotMemberPayload payload;
  qint64 stamp_msecs = c_noStamp;
  stream >> payload.m_groupUuid >> payload.m_removedUuid >> stamp_msecs >> payload.m_signerUuid >> payload.m_signature;
  if( stream.status() != QDataStream::Ok || payload.m_groupUuid.isNull() || payload.m_removedUuid.isNull() )
    return GroupNotMemberPayload();
  if( stamp_msecs != c_noStamp )
    payload.m_stamp = QDateTime::fromMSecsSinceEpoch( stamp_msecs, QTimeZone::UTC );
  if( payload.m_signature.size() != c_signatureBytes )
    payload.m_signature.clear(); // no signature at all rather than one that cannot be one

  if( ok != nullptr )
    *ok = true;
  return payload;
}

QByteArray GroupNotMemberPayload::signedBytes() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  prepare( stream );
  stream << m_groupUuid << m_removedUuid << ( m_stamp.isValid() ? m_stamp.toMSecsSinceEpoch() : c_noStamp );
  return bytes;
}

bool GroupNotMemberPayload::verify( const QByteArray& signing_public_key ) const
{
  if( m_signature.isEmpty() || signing_public_key.isEmpty() || !m_stamp.isValid() )
    return false;
  return SigningIdentity::verify( signing_public_key, SigningLabels::c_groupNotMember, signedBytes(), m_signature );
}
