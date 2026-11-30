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

#include "PingPong.h"

#include <QtEndian>

namespace PingPong
{

QByteArray packPingToken( quint32 token )
{
  QByteArray payload( sizeof( quint32 ), Qt::Uninitialized );
  qToBigEndian( token, payload.data() );
  return payload;
}

bool unpackPingToken( const QByteArray& payload, quint32& token )
{
  if( payload.size() < static_cast<qsizetype>( sizeof( quint32 ) ) )
    return false;
  token = qFromBigEndian<quint32>( payload.constData() );
  return true;
}

QByteArray packPong( quint32 token, quint32 interval_msecs )
{
  QByteArray payload( 2 * sizeof( quint32 ), Qt::Uninitialized );
  qToBigEndian( token, payload.data() );
  qToBigEndian( interval_msecs, payload.data() + sizeof( quint32 ) );
  return payload;
}

bool unpackPong( const QByteArray& payload, quint32& token, quint32& interval_msecs )
{
  if( payload.size() < static_cast<qsizetype>( 2 * sizeof( quint32 ) ) )
    return false;
  token = qFromBigEndian<quint32>( payload.constData() );
  interval_msecs = qFromBigEndian<quint32>( payload.constData() + sizeof( quint32 ) );
  return true;
}

} // namespace PingPong
