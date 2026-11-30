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

#include "OutboxMessageManager.h"

#include <algorithm>

void OutboxMessageManager::enqueue( VNumber user_id, const Message& message, std::optional<SmartSendClass::Class> send_class_hint )
{
  if( !m_pending.contains( user_id ) )
    m_waitingOrder.append( user_id ); // first message for this recipient: it joins the back of the queue of queues

  m_pending[ user_id ].append( OutboxEntry{ message, send_class_hint } );
}

QList<OutboxEntry> OutboxMessageManager::takeEntriesFor( VNumber user_id )
{
  m_waitingOrder.removeAll( user_id );
  return m_pending.take( user_id );
}

void OutboxMessageManager::requeueFront( VNumber user_id, const QList<OutboxEntry>& entries )
{
  if( entries.isEmpty() )
    return;

  if( !m_pending.contains( user_id ) )
    m_waitingOrder.prepend( user_id ); // it was drained a moment ago and is owed its turn back, at the front

  QList<OutboxEntry>& queue = m_pending[ user_id ];
  QList<OutboxEntry> restored = entries;
  restored.append( queue );
  queue = restored;
}

int OutboxMessageManager::removeIf( VNumber user_id, const std::function<bool( const Message& )>& predicate )
{
  const auto it = m_pending.find( user_id );
  if( it == m_pending.end() )
    return 0;

  const int removed = static_cast<int>( it.value().removeIf( [ &predicate ]( const OutboxEntry& entry ) { return predicate( entry.message ); } ) );
  if( it.value().isEmpty() )
  {
    m_pending.erase( it );
    m_waitingOrder.removeAll( user_id ); // nothing left to wait for: an empty queue must not hold a place in the order
  }
  return removed;
}

bool OutboxMessageManager::replaceFirst( VNumber user_id, const OutboxEntry& entry, const std::function<bool( const Message& )>& predicate )
{
  const auto it = m_pending.find( user_id );
  if( it == m_pending.end() )
    return false;

  QList<OutboxEntry>& queue = it.value();
  const auto found = std::find_if( queue.begin(), queue.end(), [ &predicate ]( const OutboxEntry& queued ) { return predicate( queued.message ); } );
  if( found == queue.end() )
    return false;
  *found = entry;
  return true;
}

int OutboxMessageManager::countFor( VNumber user_id ) const
{
  const auto it = m_pending.constFind( user_id );
  return it == m_pending.constEnd() ? 0 : it.value().size();
}

bool OutboxMessageManager::isEmpty() const noexcept
{
  return m_pending.isEmpty();
}

QList<VNumber> OutboxMessageManager::usersWithPendingMessages() const
{
  // **Insertion order, not QHash order**: the tick serves a bounded
  // number of recipients per pass, so the order decides who waits, and
  // m_pending.keys() gave whatever the hash seed of this process
  // happened to produce -- a recipient could be served several passes
  // late for no reason, and the same test could pass in one build and
  // fail in another.
  return m_waitingOrder;
}
