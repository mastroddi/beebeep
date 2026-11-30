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

#include "ConnectionTestReplyPayload.h"
#include "WireFlags.h"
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

ConnectionTestReplyPayload::ConnectionTestReplyPayload( const QUuid& test_id )
  : m_testId( test_id )
{
}

QByteArray ConnectionTestReplyPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  stream << c_formatVersion << m_testId << m_isDialedHostOwn << m_isDialedPortListener << m_listenPort;
  WireString::writeId( stream, m_observedHost );
  stream << m_observedListenPort;
  WireString::writeId( stream, m_appVersion );
  stream << static_cast<quint8>( m_wayBack ) << m_wayBackMsecs;
  return bytes;
}

ConnectionTestReplyPayload ConnectionTestReplyPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;
  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return ConnectionTestReplyPayload();

  QUuid test_id;
  bool is_dialed_host_own = false;
  bool is_dialed_port_listener = false;
  quint16 listen_port = 0;
  quint16 observed_listen_port = 0;
  quint8 way_back = 0;
  qint32 way_back_msecs = -1;
  stream >> test_id;
  is_dialed_host_own = WireFlags::readFirstBit( stream ); // each byte's other bits are a later build's
  is_dialed_port_listener = WireFlags::readFirstBit( stream );
  stream >> listen_port;
  const QString observed_host = WireString::readId( stream );
  stream >> observed_listen_port;
  const QString app_version = WireString::readId( stream );
  stream >> way_back >> way_back_msecs;
  if( stream.status() != QDataStream::Ok || test_id.isNull() )
    return ConnectionTestReplyPayload();

  ConnectionTestReplyPayload reply( test_id );
  reply.setDialedHostOwn( is_dialed_host_own );
  reply.setDialedPortListener( is_dialed_port_listener );
  reply.setListenPort( listen_port );
  reply.setObservedHost( observed_host );
  reply.setObservedListenPort( observed_listen_port );
  reply.setAppVersion( app_version );
  reply.setWayBack( way_back < static_cast<quint8>( ConnectionTestWayBack::NumConnectionTestWayBacks )
                    ? static_cast<ConnectionTestWayBack>( way_back ) : ConnectionTestWayBack::NotTried );
  reply.setWayBackMsecs( way_back_msecs );

  if( ok != nullptr )
    *ok = true;
  return reply;
}
