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

#include "RelayRefusalPayload.h"

#include <QDataStream>
#include <QIODevice>

namespace
{
/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;
}

RelayRefusalPayload::RelayRefusalPayload( const QUuid& envelope_id, Reason reason )
  : m_envelopeId( envelope_id )
  , m_reason( reason )
{
}

QByteArray RelayRefusalPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  stream << c_formatVersion << m_envelopeId << static_cast<quint8>( m_reason );
  return bytes;
}

RelayRefusalPayload RelayRefusalPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  QUuid envelope_id;
  quint8 raw_reason = 0;
  stream >> version >> envelope_id >> raw_reason;

  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion || envelope_id.isNull() )
    return RelayRefusalPayload();
  // A newer hop's reason still tells the origin its envelope went nowhere.
  if( raw_reason >= static_cast<quint8>( Reason::NumReasons ) )
    raw_reason = static_cast<quint8>( Reason::NoRoute );

  if( ok != nullptr )
    *ok = true;

  return RelayRefusalPayload( envelope_id, static_cast<Reason>( raw_reason ) );
}
