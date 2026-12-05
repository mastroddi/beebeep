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

#include "PresenceStatusPayload.h"

#include <QDataStream>
#include <QIODevice>

namespace
{

/** The format this build writes. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: a newer one only appends fields. */
constexpr quint8 c_oldestReadableVersion = 1;

/** The first value this version does not know. */
constexpr quint8 c_firstUnknown = static_cast<quint8>( PresenceStatus::NumPresenceStatus );

void prepare( QDataStream& stream )
{
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
}

} // anonymous namespace

PresenceStatusPayload::PresenceStatusPayload( PresenceStatus status, qint64 set_at_msecs, quint32 remaining_secs )
  : m_status( static_cast<quint8>( status ) ), m_fallback( static_cast<quint8>( status ) ), m_setAtMsecs( set_at_msecs ), m_remainingSecs( remaining_secs )
{
}

QByteArray PresenceStatusPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  prepare( stream );
  stream << c_formatVersion << m_status << m_fallback << m_setAtMsecs << m_remainingSecs;
  return bytes;
}

PresenceStatusPayload PresenceStatusPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  prepare( stream );
  quint8 version = 0;
  stream >> version;
  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return PresenceStatusPayload();

  PresenceStatusPayload payload;
  stream >> payload.m_status >> payload.m_fallback >> payload.m_setAtMsecs >> payload.m_remainingSecs;
  if( stream.status() != QDataStream::Ok )
    return PresenceStatusPayload();

  if( ok != nullptr )
    *ok = true;
  return payload;
}

PresenceStatus PresenceStatusPayload::shown() const noexcept
{
  if( m_status < c_firstUnknown )
    return static_cast<PresenceStatus>( m_status );
  if( m_fallback < c_firstUnknown )
    return static_cast<PresenceStatus>( m_fallback );
  return PresenceStatus::Other;
}
