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

#include "IdentityCardRequestPayload.h"

#include <QDataStream>
#include <QIODevice>

#include <algorithm>

namespace
{

/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;

/** The same bound as a peer-list gossip's entries: a request never names more than one gossip could, and a hostile count allocates nothing. */
constexpr qint32 c_maxUuids = 4096;

} // anonymous namespace

IdentityCardRequestPayload::IdentityCardRequestPayload( const QList<QUuid>& user_uuids )
 : m_userUuids( user_uuids )
{
}

qsizetype IdentityCardRequestPayload::maxUuids() noexcept
{
  return c_maxUuids;
}

QByteArray IdentityCardRequestPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  const qint32 count = static_cast<qint32>( std::min<qsizetype>( m_userUuids.size(), c_maxUuids ) );
  stream << c_formatVersion << count;
  for( qint32 i = 0; i < count; ++i )
    stream << m_userUuids.at( i );

  return bytes;
}

IdentityCardRequestPayload IdentityCardRequestPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;
  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return IdentityCardRequestPayload();

  qint32 count = 0;
  stream >> count;
  if( stream.status() != QDataStream::Ok || count < 0 || count > c_maxUuids )
    return IdentityCardRequestPayload();

  QList<QUuid> user_uuids;
  user_uuids.reserve( count );
  for( qint32 i = 0; i < count; ++i )
  {
    QUuid user_uuid;
    stream >> user_uuid;
    user_uuids.append( user_uuid );
  }

  if( stream.status() != QDataStream::Ok )
    return IdentityCardRequestPayload();

  if( ok != nullptr )
    *ok = true;

  return IdentityCardRequestPayload( user_uuids );
}
