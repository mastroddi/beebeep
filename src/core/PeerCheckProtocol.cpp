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

#include "PeerCheckProtocol.h"

#include <QDataStream>
#include <QIODevice>

namespace PeerCheckProtocol
{

QByteArray pack( const QUuid& suspect_uuid, const QUuid& group_uuid )
{
  QByteArray payload;
  QDataStream stream( &payload, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream << suspect_uuid << group_uuid;
  return payload;
}

bool unpack( const QByteArray& payload, QUuid& suspect_uuid, QUuid& group_uuid )
{
  QDataStream stream( payload );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  QUuid decoded_suspect;
  QUuid decoded_group;
  stream >> decoded_suspect >> decoded_group;
  if( stream.status() != QDataStream::Ok || decoded_suspect.isNull() || decoded_group.isNull() )
    return false;

  suspect_uuid = decoded_suspect;
  group_uuid = decoded_group;
  return true;
}

QString ignoreReasonName( IgnoreReason reason )
{
  switch( reason )
  {
  case IgnoreReason::Undecodable: return QStringLiteral( "undecodable" );
  case IgnoreReason::UnknownPeer: return QStringLiteral( "unknownPeer" );
  case IgnoreReason::NotMember: return QStringLiteral( "notMember" );
  case IgnoreReason::NotDirect: return QStringLiteral( "notDirect" );
  case IgnoreReason::AlreadyKnown: return QStringLiteral( "alreadyKnown" );
  case IgnoreReason::RateLimited: return QStringLiteral( "rateLimited" );
  case IgnoreReason::PendingFull: return QStringLiteral( "pendingFull" );
  case IgnoreReason::Coalesced: return QStringLiteral( "coalesced" );
  case IgnoreReason::RecentRead: return QStringLiteral( "recentRead" );
  case IgnoreReason::BusyOrMe: return QStringLiteral( "busyOrMe" );
  case IgnoreReason::NumIgnoreReasons: break;
  }
  return QString();
}

} // namespace PeerCheckProtocol
