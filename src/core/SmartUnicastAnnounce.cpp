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

#include "SmartUnicastAnnounce.h"
#include "NetworkDefaults.h"
#include "NetworkAddress.h"

#include <QSet>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace
{
/** @brief The widest prefix still swept whole: a /24. Wider, the run goes by aligned /24 blocks. */
constexpr int c_blockPrefixLength = 24;
/** @brief The narrowest prefix with an address to announce to besides ours: a /30 (a /31 holds only the two ends of a link). */
constexpr int c_maxSweptPrefixLength = 30;

/** @brief The private ranges a search may cross our prefix inside (RFC 1918 and the shared space of RFC 6598): network address and prefix length. */
constexpr std::array<std::pair<quint32, int>, 4> c_privateRanges{ {
  { 0x0A000000u, 8 },  // 10.0.0.0/8
  { 0xAC100000u, 12 }, // 172.16.0.0/12
  { 0xC0A80000u, 16 }, // 192.168.0.0/16
  { 0x64400000u, 10 }  // 100.64.0.0/10
} };

/** @brief The private range holding address, as its first and last address; nothing for a public address. */
std::optional<std::pair<quint32, quint32>> privateRangeOf( quint32 address )
{
  for( const auto& [ network, prefix_length ] : c_privateRanges )
  {
    const quint32 mask = ~0u << ( 32 - prefix_length );
    if( ( address & mask ) == network )
      return std::pair{ network, network | ~mask };
  }
  return std::nullopt;
}

/** @brief The one spelling of an address the round's memory compares: IPv4-mapped folded. */
QHostAddress comparable( const QHostAddress& address )
{
  return NetworkAddress::normalizedHostAddress( address );
}

/** @brief The bucket's size: never below one token, or nothing would ever leave. */
double burstOf( const AnnounceConfig& config )
{
  return static_cast<double>( std::max( 1, config.unicastBurst ) );
}
} // namespace

SmartUnicastAnnounce::SmartUnicastAnnounce( const AnnounceConfig& config, MonotonicClock monotonic_msecs, Random random )
 : m_config( config ),
   m_now( std::move( monotonic_msecs ) ),
   m_random( std::move( random ) ),
   m_tokens( burstOf( config ) ),
   m_lastRefillMsecs( m_now() ),
   m_roundOpensAtMsecs( m_lastRefillMsecs )
{
}

void SmartUnicastAnnounce::setConfig( const AnnounceConfig& config )
{
  refill();
  m_config = config;
  m_tokens = std::min( m_tokens, burstOf( m_config ) );
}

void SmartUnicastAnnounce::beginRound( RoundStart start )
{
  m_sentThisRound.clear();
  m_sentByRuns.clear();
  m_answered.clear();
  if( std::ranges::all_of( m_queues, []( const QList<QHostAddress>& queue ) { return queue.isEmpty(); } ) )
  {
    m_total = 0;
    m_sent = 0;
  }

  const qint64 now_msecs = m_now();
  const int jitter_msecs = std::max( 0, m_config.unicastStartJitterMsecs );
  m_roundOpensAtMsecs = now_msecs;
  if( start == RoundStart::Automatic && jitter_msecs > 0 && m_random )
    m_roundOpensAtMsecs += m_random( static_cast<quint32>( jitter_msecs ) + 1u );
}

bool SmartUnicastAnnounce::claim( const QHostAddress& address )
{
  const QHostAddress target = comparable( address );
  if( target.isNull() || m_sentThisRound.contains( target ) )
    return false;
  m_sentThisRound.insert( target );
  return true;
}

QList<KnownAddress> SmartUnicastAnnounce::savedRowsToAnnounce( const QList<KnownAddress>& rows ) const
{
  QList<KnownAddress> sorted = rows;
  std::stable_sort( sorted.begin(), sorted.end(), []( const KnownAddress& a, const KnownAddress& b )
  {
    if( !a.lastConnectedAt.isValid() )
      return false;
    return !b.lastConnectedAt.isValid() || a.lastConnectedAt > b.lastConnectedAt;
  } );

  QList<KnownAddress> chosen;
  QSet<QString> seen; // a host name, or an address: a name is looked up once whatever it once resolved to
  for( const KnownAddress& row : std::as_const( sorted ) )
  {
    if( chosen.size() >= std::max( 0, m_config.savedAddressesMax ) )
      break;
    const QString key = savedRowKey( row );
    if( seen.contains( key ) )
      continue;
    seen.insert( key );
    chosen.append( row );
  }
  return chosen;
}

QString SmartUnicastAnnounce::savedRowKey( const KnownAddress& row )
{
  return row.hostName.isEmpty() ? comparable( row.networkAddress.hostAddress() ).toString() : row.hostName.toLower();
}

int SmartUnicastAnnounce::searchBlocks( const AnnounceConfig& config, SearchDistance distance )
{
  const int near_blocks = std::max( 0, config.ownSubnetRadius );
  if( near_blocks == 0 )
    return 0; // the administrator's "no own-subnet run", whatever the distance
  const int medium_blocks = std::max( near_blocks, config.searchMediumNetworks );
  switch( distance )
  {
  case SearchDistance::Medium:
    return medium_blocks;
  case SearchDistance::Far:
    return std::max( medium_blocks, config.searchFarNetworks );
  case SearchDistance::Near:
  case SearchDistance::NumSearchDistances:
    break;
  }
  return near_blocks;
}

QList<QHostAddress> SmartUnicastAnnounce::ownSubnetTargets( const QList<QNetworkAddressEntry>& own_entries, int radius, bool cross_prefix )
{
  QList<QHostAddress> targets;
  if( radius <= 0 )
    return targets;

  QSet<quint32> own_addresses;
  for( const QNetworkAddressEntry& entry : own_entries )
  {
    if( entry.ip().protocol() == QAbstractSocket::IPv4Protocol )
      own_addresses.insert( entry.ip().toIPv4Address() );
  }

  QSet<quint32> taken;
  for( const QNetworkAddressEntry& entry : own_entries )
  {
    const int prefix_length = entry.prefixLength();
    if( entry.ip().protocol() != QAbstractSocket::IPv4Protocol || prefix_length < 0 || prefix_length > c_maxSweptPrefixLength )
      continue;

    const quint32 own = entry.ip().toIPv4Address();
    const quint32 mask = prefix_length == 0 ? 0u : ~0u << ( 32 - prefix_length );
    const quint32 network = own & mask;
    const quint32 broadcast = network | ~mask;

    // The blocks the nearest /24s are taken from: our prefix, or, when
    // crossing it, the private range that holds us -- never a public one.
    quint32 first_allowed = network;
    quint32 last_allowed = broadcast;
    if( cross_prefix )
    {
      if( const auto range = privateRangeOf( own ) )
      {
        first_allowed = std::min( first_allowed, range->first );
        last_allowed = std::max( last_allowed, range->second );
      }
    }

    // The /24 blocks to sweep: first our prefix whole when it is no wider
    // than one, else our /24; then the nearest ones, as many as radius.
    const qint64 own_block = own >> 8;
    const qint64 first_block = first_allowed >> 8;
    const qint64 last_block = last_allowed >> 8;
    QList<std::pair<quint32, quint32>> ranges;
    if( prefix_length >= c_blockPrefixLength )
      ranges.append( { network, broadcast } );
    else
      ranges.append( { static_cast<quint32>( own_block << 8 ), static_cast<quint32>( ( own_block << 8 ) | 0xFFu ) } );
    for( qint64 distance = 1; ranges.size() < radius && ( own_block + distance <= last_block || own_block - distance >= first_block ); ++distance )
    {
      for( const qint64 block : { own_block + distance, own_block - distance } )
      {
        if( ranges.size() < radius && block >= first_block && block <= last_block )
          ranges.append( { static_cast<quint32>( block << 8 ), static_cast<quint32>( ( block << 8 ) | 0xFFu ) } );
      }
    }

    QList<quint32> addresses;
    for( const auto& [ first, last ] : std::as_const( ranges ) )
    {
      for( quint64 address = first; address <= last; ++address )
      {
        const quint32 candidate = static_cast<quint32>( address );
        // Outside our prefix the neighbour's own is unknown: its .0 and
        // .255 are taken as a /24's network and broadcast addresses.
        const bool outside_prefix = candidate < network || candidate > broadcast;
        const quint32 last_octet = candidate & 0xFFu;
        if( outside_prefix && ( last_octet == 0u || last_octet == 0xFFu ) )
          continue;
        if( candidate != network && candidate != broadcast && !own_addresses.contains( candidate ) && !taken.contains( candidate ) )
          addresses.append( candidate );
      }
    }
    // Outward: the nearest first, above before below at the same distance.
    std::stable_sort( addresses.begin(), addresses.end(), [ own ]( quint32 a, quint32 b )
    {
      const qint64 distance_a = std::abs( static_cast<qint64>( a ) - static_cast<qint64>( own ) );
      const qint64 distance_b = std::abs( static_cast<qint64>( b ) - static_cast<qint64>( own ) );
      if( distance_a != distance_b )
        return distance_a < distance_b;
      return a > b;
    } );
    for( const quint32 address : std::as_const( addresses ) )
    {
      taken.insert( address );
      targets.append( QHostAddress( address ) );
    }
  }
  return targets;
}

QList<QHostAddress> SmartUnicastAnnounce::searchTargets( const QList<QNetworkAddressEntry>& own_entries, const AnnounceConfig& config,
                                                         SearchDistance distance, bool beyond_own_network )
{
  const bool cross_prefix = distance != SearchDistance::Near && beyond_own_network;
  return ownSubnetTargets( own_entries, searchBlocks( config, distance ), cross_prefix );
}

SmartUnicastAnnounce::SearchReach SmartUnicastAnnounce::searchReach( const QList<QNetworkAddressEntry>& own_entries, const AnnounceConfig& config,
                                                                     SearchDistance distance, bool beyond_own_network, const QList<QPair<QHostAddress, int>>& listed_networks )
{
  QList<std::pair<quint32, quint32>> own_prefixes;
  for( const QNetworkAddressEntry& entry : own_entries )
  {
    const int prefix_length = entry.prefixLength();
    if( entry.ip().protocol() != QAbstractSocket::IPv4Protocol || prefix_length < 0 || prefix_length > 32 )
      continue;
    const quint32 mask = prefix_length == 0 ? 0u : ~0u << ( 32 - prefix_length );
    const quint32 network = entry.ip().toIPv4Address() & mask;
    own_prefixes.append( { network, network | ~mask } );
  }

  const QList<QHostAddress> targets = searchTargets( own_entries, config, distance, beyond_own_network );
  SearchReach reach;
  reach.addresses = static_cast<int>( targets.size() );
  // The networks listed by hand are asked in the same round, at the same pace; an address in both once.
  QSet<QHostAddress> asked( targets.cbegin(), targets.cend() );
  if( !listed_networks.isEmpty() )
  {
    for( const QHostAddress& listed : subnetLineTargets( listed_networks, config.subnetLinesMaxNetworks ) )
      asked.insert( listed );
  }
  reach.seconds = searchSeconds( static_cast<int>( asked.size() ), config );
  reach.beyondOwnNetwork = std::any_of( targets.cbegin(), targets.cend(), [ &own_prefixes ]( const QHostAddress& target )
  {
    const quint32 address = target.toIPv4Address();
    return std::none_of( own_prefixes.cbegin(), own_prefixes.cend(), [ address ]( const std::pair<quint32, quint32>& prefix )
    {
      return address >= prefix.first && address <= prefix.second;
    } );
  } );
  return reach;
}

int SmartUnicastAnnounce::estimatedSeconds( int addresses, const AnnounceConfig& config ) noexcept
{
  const int after_burst = std::max( 0, addresses - std::max( 1, config.unicastBurst ) );
  const int per_second = std::max( 1, config.unicastPerSecond );
  return ( after_burst + per_second - 1 ) / per_second;
}

int SmartUnicastAnnounce::searchSeconds( int addresses, const AnnounceConfig& config ) noexcept
{
  const int last_answers = ( std::max( 0, config.ownSubnetRunAnswerWaitMsecs ) + 999 ) / 1000;
  const int shortest = ( static_cast<int>( NetworkDefaults::c_searchIntervalMs ) + 999 ) / 1000;
  return std::max( shortest, estimatedSeconds( addresses, config ) + last_answers );
}

bool SmartUnicastAnnounce::isPrivateSubnet( const QHostAddress& network, int prefix_length )
{
  if( network.protocol() != QAbstractSocket::IPv4Protocol || prefix_length < 0 || prefix_length > 32 )
    return false;
  const quint32 mask = prefix_length == 0 ? 0u : ~0u << ( 32 - prefix_length );
  const quint32 first = network.toIPv4Address() & mask;
  const auto range = privateRangeOf( first );
  return range.has_value() && ( first | ~mask ) <= range->second;
}

QList<QHostAddress> SmartUnicastAnnounce::subnetLineTargets( const QList<QPair<QHostAddress, int>>& subnets, int max_networks,
                                                             QList<SubnetLineCoverage>* coverage )
{
  QList<QHostAddress> targets;
  QSet<quint32> taken;
  qint64 budget = std::max( 0, max_networks );
  for( const auto& [ subnet_address, prefix_length ] : subnets )
  {
    SubnetLineCoverage covered;
    if( subnet_address.protocol() != QAbstractSocket::IPv4Protocol || prefix_length < 0 || prefix_length > c_maxSweptPrefixLength )
    {
      if( coverage != nullptr )
        coverage->append( covered );
      continue;
    }

    const quint32 mask = prefix_length == 0 ? 0u : ~0u << ( 32 - prefix_length );
    const quint32 network = subnet_address.toIPv4Address() & mask;
    const quint32 broadcast = network | ~mask;
    const qint64 blocks = prefix_length >= c_blockPrefixLength ? 1 : qint64( 1 ) << ( c_blockPrefixLength - prefix_length );
    covered.networks = std::min( blocks, budget );
    covered.leftOut = blocks - covered.networks;
    budget -= covered.networks;
    if( coverage != nullptr )
      coverage->append( covered );
    if( covered.networks == 0 )
      continue;

    const quint64 first = network;
    const quint64 last = prefix_length >= c_blockPrefixLength ? quint64( broadcast ) : first + ( quint64( covered.networks ) << 8 ) - 1;
    for( quint64 address = first; address <= last; ++address )
    {
      const quint32 candidate = static_cast<quint32>( address );
      if( candidate == network || candidate == broadcast || taken.contains( candidate ) )
        continue;
      taken.insert( candidate );
      targets.append( QHostAddress( candidate ) );
    }
  }
  return targets;
}

bool SmartUnicastAnnounce::startRun( Kind kind, const QList<QHostAddress>& targets )
{
  if( isRunning( kind ) )
    return false;
  for( const QHostAddress& target : targets )
    addToRun( kind, target );
  return true;
}

void SmartUnicastAnnounce::addToRun( Kind kind, const QHostAddress& target )
{
  const QHostAddress address = comparable( target );
  QList<QHostAddress>& queue = m_queues[ static_cast<size_t>( kind ) ];
  if( address.isNull() || queue.contains( address ) )
    return;
  queue.append( address );
  ++m_total;
}

bool SmartUnicastAnnounce::isRunning( Kind kind ) const noexcept
{
  return !m_queues[ static_cast<size_t>( kind ) ].isEmpty();
}

void SmartUnicastAnnounce::stop()
{
  for( QList<QHostAddress>& queue : m_queues )
    queue.clear();
  beginRound( RoundStart::Asked );
}

void SmartUnicastAnnounce::setDatagramsPerTarget( int datagrams ) noexcept
{
  m_datagramsPerTarget = std::clamp( datagrams, 1, std::max( 1, static_cast<int>( burstOf( m_config ) ) ) );
}

QList<SmartUnicastAnnounce::Due> SmartUnicastAnnounce::takeDue( const IsSkipped& is_skipped )
{
  refill();
  QList<Due> due;
  if( m_now() < m_roundOpensAtMsecs )
    return due; // the round's delay
  for( size_t index = 0; index < m_queues.size(); ++index )
  {
    QList<QHostAddress>& queue = m_queues[ index ];
    const double cost = static_cast<double>( m_datagramsPerTarget );
    while( !queue.isEmpty() && m_tokens >= cost )
    {
      const QHostAddress target = queue.takeFirst();
      if( m_sentThisRound.contains( target ) || ( is_skipped && is_skipped( target ) ) )
        continue; // costs no token

      m_tokens -= cost;
      m_sentThisRound.insert( target );
      m_sentByRuns.insert( target );
      ++m_sent;
      due.append( Due{ target, static_cast<Kind>( index ) } );
    }
  }
  return due;
}

std::optional<qint64> SmartUnicastAnnounce::msecsUntilNextDue()
{
  const bool any_left = std::ranges::any_of( m_queues, []( const QList<QHostAddress>& queue ) { return !queue.isEmpty(); } );
  if( !any_left )
    return std::nullopt;

  refill();
  const qint64 until_open_msecs = std::max<qint64>( 0, m_roundOpensAtMsecs - m_now() );
  const double cost = static_cast<double>( m_datagramsPerTarget );
  if( m_tokens >= cost )
    return until_open_msecs;
  const double per_second = static_cast<double>( std::max( 1, m_config.unicastPerSecond ) );
  return std::max( until_open_msecs, static_cast<qint64>( std::ceil( ( cost - m_tokens ) * 1000.0 / per_second ) ) );
}

SmartUnicastAnnounce::Progress SmartUnicastAnnounce::progress()
{
  refill();
  qsizetype waiting = 0;
  for( const QList<QHostAddress>& queue : m_queues )
    waiting += queue.size();

  Progress progress;
  progress.total = m_total;
  progress.done = m_total - static_cast<int>( waiting );
  progress.sent = m_sent;
  const double tokens_missing = std::max( 0.0, static_cast<double>( waiting ) * m_datagramsPerTarget - m_tokens );
  progress.msecsLeft = static_cast<qint64>( std::ceil( tokens_missing * 1000.0 / std::max( 1, m_config.unicastPerSecond ) ) );
  if( waiting > 0 )
    progress.msecsLeft += std::max<qint64>( 0, m_roundOpensAtMsecs - m_now() );
  return progress;
}

void SmartUnicastAnnounce::dropRun( Kind kind )
{
  QList<QHostAddress>& queue = m_queues[ static_cast<size_t>( kind ) ];
  m_total -= static_cast<int>( queue.size() );
  queue.clear();
}

bool SmartUnicastAnnounce::noteHeardFrom( const QHostAddress& address )
{
  const QHostAddress source = comparable( address );
  if( !m_sentByRuns.contains( source ) || m_answered.contains( source ) )
    return false;
  m_answered.insert( source );
  return true;
}

void SmartUnicastAnnounce::refill()
{
  const qint64 now_msecs = m_now();
  const qint64 elapsed_msecs = std::max<qint64>( 0, now_msecs - m_lastRefillMsecs );
  m_lastRefillMsecs = now_msecs;
  const double per_second = static_cast<double>( std::max( 1, m_config.unicastPerSecond ) );
  m_tokens = std::min( burstOf( m_config ), m_tokens + static_cast<double>( elapsed_msecs ) * per_second / 1000.0 );
}
