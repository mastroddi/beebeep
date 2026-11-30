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

#include "FileTransferControlPayload.h"

#include <QDataStream>
#include <QIODevice>

namespace
{
/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;
}

FileTransferControlPayload::FileTransferControlPayload( const QUuid& message_id, Action action, Reason reason )
  : m_messageId( message_id )
  , m_action( action )
  , m_reason( reason )
{
}

QByteArray FileTransferControlPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  stream << c_formatVersion
         << m_messageId
         << static_cast<quint8>( m_action )
         << static_cast<quint8>( m_reason );

  return bytes;
}

FileTransferControlPayload FileTransferControlPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;

  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return FileTransferControlPayload();

  FileTransferControlPayload data;
  quint8 action_value = 0;
  quint8 reason_value = 0;

  stream >> data.m_messageId
         >> action_value
         >> reason_value;

  // Only the action says what the payload is: an unknown reason falls back to
  // the generic LocalError, so a newer peer's Reject or Cancel still ends the transfer.
  if( stream.status() != QDataStream::Ok || action_value >= static_cast<quint8>( Action::NumActions ) )
    return FileTransferControlPayload();
  if( reason_value >= static_cast<quint8>( Reason::NumReasons ) )
    reason_value = static_cast<quint8>( Reason::LocalError );

  data.m_action = static_cast<Action>( action_value );
  data.m_reason = static_cast<Reason>( reason_value );

  if( ok != nullptr )
    *ok = true;

  return data;
}
