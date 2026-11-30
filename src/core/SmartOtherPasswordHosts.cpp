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

#include "SmartOtherPasswordHosts.h"

#include <algorithm>

bool SmartOtherPasswordHosts::noteFailed( const QHostAddress& host, qint64 now_msecs, const Params& params )
{
  bool changed = false;
  auto it = m_hosts.find( host );
  if( it == m_hosts.end() )
  {
    if( m_hosts.size() >= std::max( params.maxHosts, 1 ) )
      changed = evictOne( now_msecs, params );
    it = m_hosts.insert( host, Host{ now_msecs, now_msecs, -1 } );
  }
  else if( now_msecs - it->lastMsecs >= params.windowMsecs )
  {
    // Silent for a whole window: a new run of failures, confirmed again from scratch.
    changed = it->confirmedMsecs >= 0;
    *it = Host{ now_msecs, now_msecs, -1 };
  }

  it->lastMsecs = now_msecs;
  // A zero confirmation: the first failure counts.
  if( it->confirmedMsecs < 0 && now_msecs - it->firstMsecs >= params.confirmMsecs )
  {
    it->confirmedMsecs = now_msecs;
    changed = true;
  }
  return changed;
}

bool SmartOtherPasswordHosts::noteOpened( const QHostAddress& host )
{
  const auto it = m_hosts.constFind( host );
  if( it == m_hosts.cend() )
    return false;
  const bool was_confirmed = it->confirmedMsecs >= 0;
  m_hosts.erase( it );
  return was_confirmed;
}

bool SmartOtherPasswordHosts::expire( qint64 now_msecs, const Params& params )
{
  bool changed = false;
  for( auto it = m_hosts.begin(); it != m_hosts.end(); )
  {
    if( now_msecs - it->lastMsecs >= params.windowMsecs )
    {
      changed = changed || it->confirmedMsecs >= 0;
      it = m_hosts.erase( it );
    }
    else
    {
      ++it;
    }
  }
  return changed;
}

bool SmartOtherPasswordHosts::clear()
{
  const bool changed = std::any_of( m_hosts.cbegin(), m_hosts.cend(), []( const Host& host ) { return host.confirmedMsecs >= 0; } );
  m_hosts.clear();
  return changed;
}

QList<QHostAddress> SmartOtherPasswordHosts::confirmedNewestFirst() const
{
  QList<std::pair<qint64, QHostAddress>> confirmed;
  for( auto it = m_hosts.cbegin(); it != m_hosts.cend(); ++it )
  {
    if( it->confirmedMsecs >= 0 )
      confirmed.append( { it->confirmedMsecs, it.key() } );
  }
  // The newest first; among hosts confirmed at the same moment, by address, so the order never depends on the hash.
  std::sort( confirmed.begin(), confirmed.end(), []( const auto& a, const auto& b )
  {
    if( a.first != b.first )
      return a.first > b.first;
    return a.second.toString() < b.second.toString();
  } );
  QList<QHostAddress> hosts;
  hosts.reserve( confirmed.size() );
  for( const auto& [ confirmed_msecs, host ] : std::as_const( confirmed ) )
  {
    Q_UNUSED( confirmed_msecs )
    hosts.append( host );
  }
  return hosts;
}

bool SmartOtherPasswordHosts::evictOne( qint64 now_msecs, const Params& params )
{
  // An expired host first, then the oldest not confirmed, then the oldest of all.
  auto victim = m_hosts.end();
  for( auto it = m_hosts.begin(); it != m_hosts.end(); ++it )
  {
    if( now_msecs - it->lastMsecs >= params.windowMsecs )
    {
      victim = it;
      break;
    }
    if( victim == m_hosts.end() )
    {
      victim = it;
      continue;
    }
    const bool it_confirmed = it->confirmedMsecs >= 0;
    const bool victim_confirmed = victim->confirmedMsecs >= 0;
    if( it_confirmed != victim_confirmed )
    {
      if( !it_confirmed )
        victim = it;
    }
    else if( it->lastMsecs < victim->lastMsecs )
    {
      victim = it;
    }
  }
  if( victim == m_hosts.end() )
    return false;
  const bool was_confirmed = victim->confirmedMsecs >= 0;
  m_hosts.erase( victim );
  return was_confirmed;
}
