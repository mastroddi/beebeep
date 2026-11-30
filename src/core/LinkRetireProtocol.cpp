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

#include "LinkRetireProtocol.h"

#include <QDataStream>
#include <QIODevice>

namespace LinkRetireProtocol
{

QByteArray packLinkId( quint64 link_id )
{
  QByteArray payload;
  QDataStream stream( &payload, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream << link_id;
  return payload;
}

bool unpackLinkId( const QByteArray& payload, quint64& link_id )
{
  QDataStream stream( payload );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint64 decoded = 0;
  stream >> decoded;
  if( stream.status() != QDataStream::Ok || decoded == 0 )
    return false;

  link_id = decoded;
  return true;
}

} // namespace LinkRetireProtocol
