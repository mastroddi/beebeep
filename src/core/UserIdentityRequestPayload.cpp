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

#include "UserIdentityRequestPayload.h"
#include "WireFlags.h"

#include <QDataStream>
#include <QIODevice>

namespace
{

/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;

/** 0 means "never received an identity for you yet" -- see the class comment. */
constexpr qint64 c_neverReceivedMarker = 0;

} // anonymous namespace

UserIdentityRequestPayload::UserIdentityRequestPayload( const QDateTime& known_last_modified, bool wants_signing_key )
  : m_knownLastModified( known_last_modified ), m_wantsSigningKey( wants_signing_key )
{
}

QByteArray UserIdentityRequestPayload::toByteArray() const
{
  const qint64 msecs = m_knownLastModified.isValid() ? m_knownLastModified.toMSecsSinceEpoch() : c_neverReceivedMarker;

  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  stream << c_formatVersion << msecs << static_cast<quint8>( m_wantsSigningKey ? 1 : 0 );

  return bytes;
}

UserIdentityRequestPayload UserIdentityRequestPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;

  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return UserIdentityRequestPayload();

  qint64 msecs = c_neverReceivedMarker;
  stream >> msecs;

  const bool wants_signing_key = WireFlags::readFirstBit( stream ); // the byte's other bits are a later build's

  if( stream.status() != QDataStream::Ok )
    return UserIdentityRequestPayload();

  if( ok != nullptr )
    *ok = true;

  const QDateTime known_last_modified = msecs == c_neverReceivedMarker ? QDateTime() : QDateTime::fromMSecsSinceEpoch( msecs );
  return UserIdentityRequestPayload( known_last_modified, wants_signing_key );
}
