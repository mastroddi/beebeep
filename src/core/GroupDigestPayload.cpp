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

#include "GroupDigestPayload.h"
#include "GroupDigest.h"

#include <QDataStream>
#include <QIODevice>

#include <algorithm>

namespace
{

/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;

/** More groups than a node ever shares with one peer: what a writer sends and a reader keeps. */
constexpr qsizetype c_maxGroups = 1024;

} // anonymous namespace

GroupDigestPayload::GroupDigestPayload( const QMap<QUuid, QByteArray>& digests )
 : m_digests( digests )
{
}

qsizetype GroupDigestPayload::maxGroups() noexcept
{
  return c_maxGroups;
}

QByteArray GroupDigestPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  const quint16 count = static_cast<quint16>( std::min( m_digests.size(), c_maxGroups ) );
  stream << c_formatVersion << count;
  quint16 written = 0;
  for( auto it = m_digests.cbegin(); it != m_digests.cend() && written < count; ++it, ++written )
  {
    // Exactly c_size bytes each: a shorter digest is padded, a longer one cut.
    QByteArray digest = it.value().left( GroupDigest::c_size );
    digest.resize( GroupDigest::c_size, '\0' );
    stream << it.key();
    stream.writeRawData( digest.constData(), static_cast<int>( digest.size() ) );
  }

  return bytes;
}

GroupDigestPayload GroupDigestPayload::fromByteArray( const QByteArray& bytes, bool* ok )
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
    return GroupDigestPayload();

  QMap<QUuid, QByteArray> digests;
  for( quint16 i = 0; i < count; ++i )
  {
    QUuid group_uuid;
    QByteArray digest( GroupDigest::c_size, Qt::Uninitialized );
    stream >> group_uuid;
    if( stream.readRawData( digest.data(), static_cast<int>( digest.size() ) ) != digest.size() || stream.status() != QDataStream::Ok )
      return GroupDigestPayload();
    if( digests.size() < c_maxGroups )
      digests.insert( group_uuid, digest );
  }

  if( ok != nullptr )
    *ok = true;

  return GroupDigestPayload( digests );
}
