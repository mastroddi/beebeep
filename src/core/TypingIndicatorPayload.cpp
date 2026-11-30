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

#include "TypingIndicatorPayload.h"

#include <QDataStream>
#include <QIODevice>

namespace
{
/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;
}

TypingIndicatorPayload::TypingIndicatorPayload( const QUuid& group_uuid, ChatActivity activity )
  : m_groupUuid( group_uuid )
  , m_activity( activity )
{
}

QByteArray TypingIndicatorPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  stream << c_formatVersion
         << m_groupUuid
         << static_cast<quint8>( m_activity );

  return bytes;
}

TypingIndicatorPayload TypingIndicatorPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;

  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return TypingIndicatorPayload();

  TypingIndicatorPayload data;
  quint8 activity = 0;

  stream >> data.m_groupUuid
         >> activity;

  if( stream.status() != QDataStream::Ok )
    return TypingIndicatorPayload();
  // A newer peer's activity shows as typing: something is being composed, and it clears as any other.
  if( activity >= static_cast<quint8>( ChatActivity::NumChatActivities ) )
    activity = static_cast<quint8>( ChatActivity::Typing );

  data.m_activity = static_cast<ChatActivity>( activity );

  if( ok != nullptr )
    *ok = true;

  return data;
}
