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


#include "SmartDefaultChatPace.h"

#include <algorithm>
#include <utility>

SmartDefaultChatPace::SmartDefaultChatPace( const DefaultChatConfig& config, MonotonicClock monotonic_msecs )
 : m_config( config ),
   m_now( std::move( monotonic_msecs ) )
{
}

void SmartDefaultChatPace::setConfig( const DefaultChatConfig& config ) noexcept
{
  m_config = config;
}

bool SmartDefaultChatPace::trySpend( VNumber sender_id, bool is_legacy )
{
  const qint64 now_msecs = m_now();
  auto it = m_buckets.find( sender_id );
  if( it == m_buckets.end() )
  {
    forgetFullSenders( now_msecs ); // at most c_maxSenders steps, and only for a sender not kept
    if( m_buckets.size() >= c_maxSenders )
      return false; // every kept sender is still spending: a new one waits, the table never grows

    Bucket bucket{ 0, now_msecs, is_legacy };
    bucket.tokens = burstOf( bucket );
    it = m_buckets.insert( sender_id, bucket );
  }
  else
  {
    refill( it.value(), now_msecs ); // earned under the numbers it was spending by
    if( it->isLegacy != is_legacy )
    {
      it->isLegacy = is_legacy; // the sender changed generation: its new numbers from now on
      it->tokens = std::min( it->tokens, burstOf( it.value() ) );
    }
  }

  if( it->tokens <= 0 )
    return false;

  --it->tokens;
  return true;
}

void SmartDefaultChatPace::refund( VNumber sender_id )
{
  auto it = m_buckets.find( sender_id );
  if( it == m_buckets.end() )
    return; // forgotten, so full: nothing to give back

  it->tokens = std::min( it->tokens + 1, burstOf( it.value() ) );
}

int SmartDefaultChatPace::burstOf( const Bucket& bucket ) const noexcept
{
  return bucket.isLegacy ? m_config.legacyPaceBurst : m_config.paceBurst;
}

bool SmartDefaultChatPace::refill( Bucket& bucket, qint64 now_msecs ) const noexcept
{
  const int burst = burstOf( bucket );
  const qint64 interval_msecs = std::max( 1, bucket.isLegacy ? m_config.legacyPaceIntervalMsecs : m_config.paceIntervalMsecs );
  const qint64 earned = std::max<qint64>( 0, now_msecs - bucket.countedFrom ) / interval_msecs;
  if( earned > 0 )
  {
    bucket.tokens = static_cast<int>( std::min<qint64>( bucket.tokens + earned, burst ) );
    bucket.countedFrom += earned * interval_msecs;
  }
  if( bucket.tokens >= burst )
    bucket.countedFrom = now_msecs; // a full bucket earns nothing: the next token is counted from now
  return bucket.tokens >= burst;
}

void SmartDefaultChatPace::forgetFullSenders( qint64 now_msecs )
{
  for( auto it = m_buckets.begin(); it != m_buckets.end(); )
  {
    if( refill( it.value(), now_msecs ) )
      it = m_buckets.erase( it );
    else
      ++it;
  }
}
