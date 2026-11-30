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

#include <QMap>

#include <algorithm>

void CirclesHeard::note( const QUuid& uuid, const CircleSight::Facts& facts, const QByteArray& e2e_key, qint64 expires_at_msecs, qint64 noted_at )
{
  Entry& entry = m_entries[ uuid ];
  entry.facts = facts;
  entry.e2eKey = e2e_key;
  entry.expiresAtMsecs = expires_at_msecs;
  entry.notedAt = noted_at;
}

const CirclesHeard::Entry* CirclesHeard::entryUnder( const QUuid& uuid, const QByteArray& pinned_e2e_key ) const
{
  const auto entry = m_entries.constFind( uuid );
  if( entry == m_entries.cend() || ( !pinned_e2e_key.isEmpty() && entry->e2eKey != pinned_e2e_key ) )
    return Q_NULLPTR;
  return &entry.value();
}

std::optional<qint64> CirclesHeard::notedAtOf( const QUuid& uuid, const QByteArray& pinned_e2e_key ) const
{
  const Entry* entry = entryUnder( uuid, pinned_e2e_key );
  if( entry == Q_NULLPTR )
    return std::nullopt;
  return entry->notedAt;
}

std::optional<CircleSight::Facts> CirclesHeard::factsOf( const QUuid& uuid, const QByteArray& pinned_e2e_key ) const
{
  const Entry* entry = entryUnder( uuid, pinned_e2e_key );
  if( entry == Q_NULLPTR )
    return std::nullopt;
  return entry->facts;
}

QList<QUuid> CirclesHeard::uuids() const
{
  return m_entries.keys();
}

QList<CirclesHeard::Name> CirclesHeard::names() const
{
  // key -> spelling -> installations writing it so
  QHash<QString, QMap<QString, int>> spellings;
  for( const Entry& entry : m_entries )
  {
    for( const CircleName& name : entry.facts.circles.names() )
      ++spellings[ name.key() ][ name.text() ];
  }

  QList<Name> result;
  result.reserve( spellings.size() );
  for( const QMap<QString, int>& by_spelling : std::as_const( spellings ) )
  {
    Name name;
    int most_written = 0;
    for( auto it = by_spelling.cbegin(); it != by_spelling.cend(); ++it )
    {
      name.count += it.value();
      if( it.value() > most_written ) // in QString order: the first of two as common wins
      {
        most_written = it.value();
        name.text = it.key();
      }
    }
    result.append( name );
  }
  std::ranges::sort( result, []( const Name& one, const Name& other )
  {
    return one.count != other.count ? one.count > other.count : one.text < other.text;
  } );
  return result;
}

QList<CirclesHeard::Expired> CirclesHeard::expire( qint64 now_msecs )
{
  QList<Expired> expired;
  m_entries.removeIf( [ now_msecs, &expired ]( const QHash<QUuid, Entry>::iterator& it )
  {
    if( it->expiresAtMsecs > now_msecs )
      return false;
    expired.append( Expired{ it.key(), it->facts, it->notedAt, it->e2eKey } );
    return true;
  } );
  return expired;
}

void CirclesHeard::forget( const QUuid& uuid )
{
  m_entries.remove( uuid );
}
