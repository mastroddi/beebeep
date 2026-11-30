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


#include "CompactOutbox.h"

#include <algorithm>

void CompactOutbox::setLimits( qint64 hold_msecs, int max_attempts ) noexcept
{
  m_holdMsecs = std::max<qint64>( hold_msecs, 1 );
  m_maxAttempts = std::max( max_attempts, 1 );
}

void CompactOutbox::add( const QUuid& user, quint32 message_id, quint8 content_kind, const QByteArray& content, qint64 now_msecs )
{
  QList<Entry>& entries = m_entries[ user ];
  for( const Entry& entry : std::as_const( entries ) )
  {
    if( entry.messageId == message_id )
      return;
  }

  Entry entry;
  entry.user = user;
  entry.messageId = message_id;
  entry.contentKind = content_kind;
  entry.content = content;
  entry.queuedMsecs = now_msecs;
  entries.append( entry );
}

std::optional<CompactOutbox::Entry> CompactOutbox::attempt( const QUuid& user, quint32 message_id, qint64 now_msecs )
{
  const auto it = m_entries.find( user );
  if( it == m_entries.end() )
    return std::nullopt;

  QList<Entry>& entries = *it;
  const auto entry = std::find_if( entries.begin(), entries.end(), [ message_id ]( const Entry& candidate ) { return candidate.messageId == message_id; } );
  if( entry == entries.end() )
    return std::nullopt;
  std::optional<Entry> attempted;
  if( entry->attempts >= m_maxAttempts || now_msecs - entry->queuedMsecs >= m_holdMsecs )
    entries.erase( entry );
  else
  {
    ++entry->attempts;
    attempted = *entry;
  }
  if( entries.isEmpty() )
    m_entries.erase( it );
  return attempted;
}

CompactOutbox::Due CompactOutbox::due( const QUuid& user, qint64 now_msecs )
{
  Due due;
  const auto it = m_entries.find( user );
  if( it == m_entries.end() )
    return due;

  QList<Entry>& entries = *it;
  for( auto entry = entries.begin(); entry != entries.end(); )
  {
    if( entry->attempts >= m_maxAttempts || now_msecs - entry->queuedMsecs >= m_holdMsecs )
    {
      due.givenUp.append( *entry );
      entry = entries.erase( entry );
      continue;
    }
    ++entry->attempts;
    due.send.append( *entry );
    ++entry;
  }
  if( entries.isEmpty() )
    m_entries.erase( it );
  return due;
}

QList<quint32> CompactOutbox::acknowledge( const QUuid& user, const QList<quint32>& message_ids )
{
  QList<quint32> acknowledged;
  const auto it = m_entries.find( user );
  if( it == m_entries.end() )
    return acknowledged;

  it->removeIf( [ &message_ids, &acknowledged ]( const Entry& entry )
  {
    if( !message_ids.contains( entry.messageId ) )
      return false;
    acknowledged.append( entry.messageId );
    return true;
  } );
  if( it->isEmpty() )
    m_entries.erase( it );
  return acknowledged;
}

QList<CompactOutbox::Entry> CompactOutbox::expire( qint64 now_msecs )
{
  QList<Entry> given_up;
  for( auto it = m_entries.begin(); it != m_entries.end(); )
  {
    it->removeIf( [ this, now_msecs, &given_up ]( const Entry& entry )
    {
      if( now_msecs - entry.queuedMsecs < m_holdMsecs )
        return false;
      given_up.append( entry );
      return true;
    } );
    it = it->isEmpty() ? m_entries.erase( it ) : std::next( it );
  }
  return given_up;
}

void CompactOutbox::removeUser( const QUuid& user )
{
  m_entries.remove( user );
}

qsizetype CompactOutbox::pendingFor( const QUuid& user ) const
{
  return m_entries.value( user ).size();
}

QList<quint32> CompactOutbox::messageIdsFor( const QUuid& user ) const
{
  QList<quint32> message_ids;
  for( const Entry& entry : m_entries.value( user ) )
    message_ids.append( entry.messageId );
  return message_ids;
}

qsizetype CompactOutbox::size() const noexcept
{
  qsizetype count = 0;
  for( const QList<Entry>& entries : m_entries )
    count += entries.size();
  return count;
}
