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



#include "CirclesHeard.h"

bool CirclesHeard::Heard::isInSightOf( const CircleSight::Facts& local ) const
{
  return CircleSight::inSight( local, CircleSight::heard( local.circles, circleTokens, id, relay ) );
}

void CirclesHeard::note( const QUuid& uuid, const Heard& heard, qint64 expires_at_msecs )
{
  Entry& entry = m_entries[ uuid ];
  entry.heard = heard;
  entry.expiresAtMsecs = expires_at_msecs;
}

std::optional<CirclesHeard::Heard> CirclesHeard::heardOf( const QUuid& uuid ) const
{
  const auto entry = m_entries.constFind( uuid );
  if( entry == m_entries.cend() )
    return std::nullopt;
  return entry->heard;
}

QList<QUuid> CirclesHeard::uuids() const
{
  return m_entries.keys();
}

QList<CirclesHeard::Expired> CirclesHeard::expire( qint64 now_msecs )
{
  QList<Expired> expired;
  m_entries.removeIf( [ now_msecs, &expired ]( const QHash<QUuid, Entry>::iterator& it )
  {
    if( it->expiresAtMsecs > now_msecs )
      return false;
    expired.append( Expired{ it.key(), it->heard } );
    return true;
  } );
  return expired;
}

void CirclesHeard::forget( const QUuid& uuid )
{
  m_entries.remove( uuid );
}
