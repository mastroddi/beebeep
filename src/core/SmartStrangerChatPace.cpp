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



#include "SmartStrangerChatPace.h"

#include <algorithm>
#include <utility>

namespace
{

constexpr qint64 c_msecsPerMinute = 60000;

} // anonymous namespace

SmartStrangerChatPace::SmartStrangerChatPace( const StrangerChatConfig& config, MonotonicClock monotonic_msecs )
 : m_config( config ),
   m_now( std::move( monotonic_msecs ) )
{
}

void SmartStrangerChatPace::setConfig( const StrangerChatConfig& config ) noexcept
{
  m_config = config;
}

bool SmartStrangerChatPace::trySpend( VNumber sender_id, Kind kind )
{
  const qint64 now_msecs = m_now();
  QHash<VNumber, Bucket>& buckets = bucketsOf( kind );
  auto it = buckets.find( sender_id );
  if( it == buckets.end() )
  {
    forgetFullSenders( buckets, now_msecs ); // at most c_maxSenders steps, and only for a sender not kept
    if( buckets.size() >= c_maxSenders )
      return false; // every kept sender is still spending: a new one waits, the table never grows
    it = buckets.insert( sender_id, Bucket{ std::max( 1, m_config.paceBurst ), now_msecs } );
  }
  else
    refill( it.value(), now_msecs );

  if( it->tokens <= 0 )
    return false;

  --it->tokens;
  return true;
}

void SmartStrangerChatPace::refund( VNumber sender_id )
{
  auto it = m_acked.find( sender_id );
  if( it == m_acked.end() )
    return; // forgotten, so full: nothing to give back

  it->tokens = std::min( it->tokens + 1, std::max( 1, m_config.paceBurst ) );
}

int SmartStrangerChatPace::trackedSenders( Kind kind ) const noexcept
{
  return static_cast<int>( kind == Kind::Acked ? m_acked.size() : m_bestEffort.size() );
}

QHash<VNumber, SmartStrangerChatPace::Bucket>& SmartStrangerChatPace::bucketsOf( Kind kind ) noexcept
{
  return kind == Kind::Acked ? m_acked : m_bestEffort;
}

qint64 SmartStrangerChatPace::intervalMsecs() const noexcept
{
  return std::max<qint64>( 1, c_msecsPerMinute / std::max( 1, m_config.pacePerMinute ) );
}

bool SmartStrangerChatPace::refill( Bucket& bucket, qint64 now_msecs ) const noexcept
{
  const int burst = std::max( 1, m_config.paceBurst );
  const qint64 interval_msecs = intervalMsecs();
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

void SmartStrangerChatPace::forgetFullSenders( QHash<VNumber, Bucket>& buckets, qint64 now_msecs )
{
  for( auto it = buckets.begin(); it != buckets.end(); )
  {
    if( refill( it.value(), now_msecs ) )
      it = buckets.erase( it );
    else
      ++it;
  }
}
