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

#include "GroupRequestPayload.h"
#include "GroupDigestPayload.h"

#include <QDataStream>
#include <QIODevice>

#include <algorithm>

namespace
{

/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;

} // anonymous namespace

GroupRequestPayload::GroupRequestPayload( const QList<QUuid>& group_uuids )
 : m_groupUuids( group_uuids )
{
}

qsizetype GroupRequestPayload::maxGroups() noexcept
{
  return GroupDigestPayload::maxGroups();
}

QByteArray GroupRequestPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  const quint16 count = static_cast<quint16>( std::min( m_groupUuids.size(), maxGroups() ) );
  stream << c_formatVersion << count;
  for( quint16 i = 0; i < count; ++i )
    stream << m_groupUuids.at( i );

  return bytes;
}

GroupRequestPayload GroupRequestPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  quint16 count = 0;
  stream >> version >> count;
  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return GroupRequestPayload();

  QList<QUuid> group_uuids;
  group_uuids.reserve( std::min<qsizetype>( count, maxGroups() ) );
  for( quint16 i = 0; i < count; ++i )
  {
    QUuid group_uuid;
    stream >> group_uuid;
    if( stream.status() != QDataStream::Ok )
      return GroupRequestPayload();
    if( group_uuids.size() < maxGroups() )
      group_uuids.append( group_uuid );
  }

  if( ok != nullptr )
    *ok = true;

  return GroupRequestPayload( group_uuids );
}
