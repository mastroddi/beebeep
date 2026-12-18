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

#include "SmartNewIdentityPace.h"

#include <algorithm>
#include <utility>

SmartNewIdentityPace::SmartNewIdentityPace( const NetworkLimitsConfig& config, MonotonicClock monotonic_msecs )
  : m_config( config ),
    m_now( std::move( monotonic_msecs ) )
{
}

void SmartNewIdentityPace::setConfig( const NetworkLimitsConfig& config ) noexcept
{
  m_config = config;
}

bool SmartNewIdentityPace::trySpend( const QHostAddress& host )
{
  return trySpendFrom( hostKey( host ) );
}

bool SmartNewIdentityPace::trySpendOverBluetooth()
{
  return trySpendFrom( QByteArrayLiteral( "bluetooth" ) ); // 9 bytes: never a host's, which has 4 or 8
}

bool SmartNewIdentityPace::trySpendFrom( const QByteArray& key )
{
  const qint64 now_msecs = m_now();
  auto it = m_buckets.find( key );
  if( it == m_buckets.end() )
  {
    forgetFullHosts( now_msecs ); // at most c_maxHosts steps, and only for a host not kept
    if( m_buckets.size() >= c_maxHosts )
      return false; // every kept host is still spending: a new one waits, the table never grows
    it = m_buckets.insert( key, Bucket{ std::max( 1, m_config.newIdentitiesPerHostBurst ), now_msecs } );
  }
  else
    refill( it.value(), now_msecs );

  if( it->tokens <= 0 )
    return false;

  --it->tokens;
  return true;
}

QByteArray SmartNewIdentityPace::hostKey( const QHostAddress& host )
{
  bool is_ipv4 = false;
  const quint32 ipv4 = host.toIPv4Address( &is_ipv4 ); // an IPv4-mapped IPv6 address too
  if( is_ipv4 )
  {
    QByteArray key( 4, Qt::Uninitialized );
    for( int i = 0; i < 4; ++i )
      key[ i ] = static_cast<char>( ( ipv4 >> ( 24 - 8 * i ) ) & 0xff );
    return key;
  }
  const Q_IPV6ADDR ipv6 = host.toIPv6Address();
  return QByteArray( reinterpret_cast<const char*>( ipv6.c ), 8 ); // the /64
}

int SmartNewIdentityPace::trackedHosts() const noexcept
{
  return static_cast<int>( m_buckets.size() );
}

bool SmartNewIdentityPace::refill( Bucket& bucket, qint64 now_msecs ) const noexcept
{
  const int burst = std::max( 1, m_config.newIdentitiesPerHostBurst );
  const qint64 interval_msecs = std::max<qint64>( 1, qint64( m_config.newIdentityRefillSecs ) * 1000 );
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

void SmartNewIdentityPace::forgetFullHosts( qint64 now_msecs )
{
  for( auto it = m_buckets.begin(); it != m_buckets.end(); )
  {
    if( refill( it.value(), now_msecs ) )
      it = m_buckets.erase( it );
    else
      ++it;
  }
}
