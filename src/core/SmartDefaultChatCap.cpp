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

#include "SmartDefaultChatCap.h"
#include "DefaultChatName.h"

#include <algorithm>
#include <utility>

SmartDefaultChatCap::SmartDefaultChatCap( const DefaultChatConfig& config, MonotonicClock monotonic_msecs )
 : m_config( config ),
   m_now( std::move( monotonic_msecs ) )
{
}

void SmartDefaultChatCap::setConfig( const DefaultChatConfig& config ) noexcept
{
  m_config = config;
}

bool SmartDefaultChatCap::noteOnlineUsers( int online_users )
{
  const qint64 now_msecs = m_now();
  m_onlineUsers = std::max( 0, online_users );

  // One slice of the window per bucket, so the list stays bounded whatever
  // the rate Core tells counts at (every tick, and again before each send).
  const qint64 bucket_msecs = std::max<qint64>( 1, m_config.peakWindowMsecs / c_maxPeakBuckets );
  if( !m_buckets.isEmpty() && now_msecs - m_buckets.last().startedAt < bucket_msecs )
  {
    PeakBucket& current = m_buckets.last();
    current.lastAt = now_msecs;
    current.count = std::max( current.count, m_onlineUsers );
  }
  else
  {
    m_buckets.append( PeakBucket{ now_msecs, now_msecs, m_onlineUsers } );
  }

  prune( now_msecs );

  const bool was_allowed = m_maySend;
  if( m_maySend && m_onlineUsersPeak >= m_config.maxOnlineUsers )
    m_maySend = false;
  else if( !m_maySend && m_onlineUsersPeak <= m_config.resumeOnlineUsers && m_onlineUsersPeak < m_config.maxOnlineUsers )
    m_maySend = true; // the second test keeps a resume at or above the cap (warned about by the store) from flipping on every call

  return m_maySend != was_allowed;
}

QString SmartDefaultChatCap::refusalReason() const
{
  if( m_maySend )
    return QString();

  return QStringLiteral( "too many people online for %1: use a group" ).arg( DefaultChatName::englishTitle() );
}

void SmartDefaultChatCap::prune( qint64 now_msecs )
{
  while( !m_buckets.isEmpty() && now_msecs - m_buckets.first().lastAt >= m_config.peakWindowMsecs )
    m_buckets.removeFirst();

  m_onlineUsersPeak = 0;
  for( const PeakBucket& bucket : std::as_const( m_buckets ) )
    m_onlineUsersPeak = std::max( m_onlineUsersPeak, bucket.count );
}
