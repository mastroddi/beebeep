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

#include "ConnectionTestRequestPayload.h"
#include "WireString.h"

#include <QDataStream>
#include <QIODevice>

namespace
{

/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;

} // anonymous namespace

ConnectionTestRequestPayload::ConnectionTestRequestPayload( const QUuid& test_id, const QString& dialed_host, quint16 dialed_port, quint64 link_id )
  : m_testId( test_id ), m_dialedHost( dialed_host ), m_dialedPort( dialed_port ), m_linkId( link_id )
{
}

QByteArray ConnectionTestRequestPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  stream << c_formatVersion << m_testId;
  WireString::writeId( stream, m_dialedHost );
  stream << m_dialedPort << m_linkId;
  return bytes;
}

ConnectionTestRequestPayload ConnectionTestRequestPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;
  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return ConnectionTestRequestPayload();

  QUuid test_id;
  quint16 dialed_port = 0;
  quint64 link_id = 0;
  stream >> test_id;
  const QString dialed_host = WireString::readId( stream );
  stream >> dialed_port >> link_id;
  if( stream.status() != QDataStream::Ok || test_id.isNull() )
    return ConnectionTestRequestPayload();

  if( ok != nullptr )
    *ok = true;
  return ConnectionTestRequestPayload( test_id, dialed_host, dialed_port, link_id );
}
