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

#include "PeerListDigestPayload.h"

#include <QDataStream>
#include <QIODevice>

namespace
{

/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;

/**
 * @brief XORs one uuid into another, field by field.
 *
 * **Deliberately the four fields, not toRfc4122()**: the two are the same
 * sixteen bytes (QDataStream serializes a QUuid as exactly these fields, so
 * XOR-ing them is XOR-ing the wire bytes), and this one allocates
 * nothing -- addUuid() runs once per known peer on every digest built,
 * which at the sizes the node is built for is a per-tick cost.
 */
void xorUuidInto( QUuid& target, const QUuid& user_uuid ) noexcept
{
  target.data1 ^= user_uuid.data1;
  target.data2 ^= user_uuid.data2;
  target.data3 ^= user_uuid.data3;
  for( int i = 0; i < 8; ++i )
    target.data4[ i ] ^= user_uuid.data4[ i ];
}

} // anonymous namespace

void PeerListDigestPayload::addUuid( const QUuid& user_uuid )
{
  ++m_entryCount;
  xorUuidInto( m_xorOfUuids, user_uuid );
}

void PeerListDigestPayload::removeUuid( const QUuid& user_uuid )
{
  if( m_entryCount > 0 )
    --m_entryCount;
  xorUuidInto( m_xorOfUuids, user_uuid );
}

bool PeerListDigestPayload::operator==( const PeerListDigestPayload& other ) const noexcept
{
  return m_entryCount == other.m_entryCount && m_xorOfUuids == other.m_xorOfUuids;
}

bool PeerListDigestPayload::operator!=( const PeerListDigestPayload& other ) const noexcept
{
  return !( *this == other );
}

QByteArray PeerListDigestPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  stream << c_formatVersion << m_entryCount << m_xorOfUuids;

  return bytes;
}

PeerListDigestPayload PeerListDigestPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;

  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return PeerListDigestPayload();

  PeerListDigestPayload payload;
  stream >> payload.m_entryCount >> payload.m_xorOfUuids;

  if( stream.status() != QDataStream::Ok )
    return PeerListDigestPayload();

  if( ok != nullptr )
    *ok = true;

  return payload;
}
