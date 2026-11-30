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

#include "PrefixReachabilityMemory.h"

#include <algorithm>
#include <utility>

namespace
{

/** The guess for a remote prefix, whose real mask cannot be known. */
constexpr int c_remoteIPv4PrefixLength = 24;
constexpr int c_remoteIPv6PrefixLength = 64;

/** @brief address with an IPv4-mapped IPv6 form folded to IPv4 and its scope dropped, as a prefix is computed on. */
QHostAddress plainAddress( const QHostAddress& address )
{
  bool is_ipv4 = false;
  const quint32 ipv4 = address.toIPv4Address( &is_ipv4 );
  if( is_ipv4 )
    return QHostAddress( ipv4 );
  QHostAddress unscoped = address;
  unscoped.setScopeId( QString() );
  return unscoped;
}

/** @brief "network/length" for address inside a prefix of prefix_length bits. */
QString subnetText( const QHostAddress& address, int prefix_length )
{
  const QPair<QHostAddress, int> subnet = QHostAddress::parseSubnet( QStringLiteral( "%1/%2" ).arg( address.toString() ).arg( prefix_length ) );
  return QStringLiteral( "%1/%2" ).arg( subnet.first.toString() ).arg( subnet.second );
}

} // anonymous namespace

PrefixReachabilityMemory::PrefixReachabilityMemory( const DialConfig& config )
 : m_config( config )
{
}

void PrefixReachabilityMemory::setConfig( const DialConfig& config )
{
  m_config = config;
  m_prefixesExpireFromMsecs = std::numeric_limits<qint64>::min(); // the maximum age may have shrunk
}

void PrefixReachabilityMemory::setOwnSubnets( const QList<QNetworkAddressEntry>& own_subnets )
{
  m_ownSubnets = own_subnets;
}

QString PrefixReachabilityMemory::prefixOf( const QHostAddress& address ) const
{
  ++m_prefixComputations;
  const QHostAddress plain = plainAddress( address );
  for( const QNetworkAddressEntry& entry : m_ownSubnets )
  {
    const QHostAddress own = plainAddress( entry.ip() );
    if( own.protocol() == plain.protocol() && entry.prefixLength() >= 0 && plain.isInSubnet( own, entry.prefixLength() ) )
      return subnetText( own, entry.prefixLength() );
  }

  return subnetText( plain, plain.protocol() == QAbstractSocket::IPv4Protocol ? c_remoteIPv4PrefixLength : c_remoteIPv6PrefixLength );
}

PrefixReachabilityMemory::State PrefixReachabilityMemory::stateOf( const QHostAddress& address ) const
{
  const auto it = m_prefixes.constFind( prefixOf( address ) );
  return it != m_prefixes.constEnd() ? it->state : State::Unknown;
}

PrefixReachabilityMemory::Verdict PrefixReachabilityMemory::verdictFor( const NetworkAddress& address, qint64 now_msecs ) const
{
  return verdictForKey( prefixOf( address.hostAddress() ), now_msecs );
}

quint64 PrefixReachabilityMemory::prefixComputations() const noexcept
{
  return m_prefixComputations;
}

PrefixReachabilityMemory::Verdict PrefixReachabilityMemory::verdictForKey( const QString& prefix_key, qint64 now_msecs ) const
{
  const auto it = m_prefixes.constFind( prefix_key );
  if( it == m_prefixes.constEnd() )
    return Verdict::Dial; // never seen: this is its first probe

  const Prefix& prefix = it.value();
  switch( prefix.state )
  {
  case State::Good:
    return Verdict::Dial;
  case State::Unknown:
    return prefix.probeInFlight.has_value() ? Verdict::Wait : Verdict::Dial;
  case State::Filtered:
    if( prefix.probeInFlight.has_value() )
      return Verdict::Never;
    return prefix.lastProbeAtMsecs < 0 || now_msecs - prefix.lastProbeAtMsecs >= m_config.prefixFilteredProbeMsecs ? Verdict::Dial : Verdict::Never;
  }
  return Verdict::Dial;
}

void PrefixReachabilityMemory::noteProbeStarted( const NetworkAddress& address, qint64 now_msecs )
{
  Prefix& prefix = m_prefixes[ prefixOf( address.hostAddress() ) ];
  prefix.touchedMsecs = now_msecs;
  if( prefix.state == State::Good )
    return; // nothing to probe

  prefix.probeInFlight = address.toString();
  if( prefix.state == State::Filtered )
    prefix.lastProbeAtMsecs = now_msecs;
  prune( now_msecs );
}

void PrefixReachabilityMemory::noteDialEnded( const NetworkAddress& address, std::optional<DialOutcome> outcome, qint64 now_msecs )
{
  const QString key = prefixOf( address.hostAddress() );
  const QString address_text = address.toString();
  auto it = m_prefixes.find( key );
  if( it == m_prefixes.end() )
  {
    // Only what teaches something opens an entry: a success or a timeout.
    if( outcome != DialOutcome::Handshaked && outcome != DialOutcome::Timeout )
      return;
    it = m_prefixes.insert( key, Prefix{} );
  }

  Prefix& prefix = it.value();
  prefix.touchedMsecs = now_msecs;
  if( prefix.probeInFlight == address_text )
    prefix.probeInFlight.reset();

  if( outcome == DialOutcome::Handshaked )
  {
    prefix.state = State::Good; // sticky until the network changes
    prefix.timedOutAddresses.clear();
  }
  else if( outcome == DialOutcome::Timeout && prefix.state == State::Unknown )
  {
    // Keyed by host, not host:port: one switched-off machine is one silence.
    prefix.timedOutAddresses.insert( address.hostAddress().toString() );
    if( prefix.timedOutAddresses.size() >= m_config.prefixFilteredAfterTimeouts )
    {
      prefix.state = State::Filtered;
      prefix.lastProbeAtMsecs = now_msecs;
      prefix.timedOutAddresses.clear();
    }
  }

  prune( now_msecs );
}

void PrefixReachabilityMemory::forget()
{
  m_prefixes.clear();
}

int PrefixReachabilityMemory::prefixCount() const noexcept
{
  return static_cast<int>( m_prefixes.size() );
}

int PrefixReachabilityMemory::prefixCount( State state ) const
{
  return static_cast<int>( std::ranges::count_if( m_prefixes, [ state ]( const Prefix& prefix ) { return prefix.state == state; } ) );
}

void PrefixReachabilityMemory::prune( qint64 now_msecs )
{
  // Not a full pass per call, as SmartDialer::pruneAddressStates() explains:
  // the oldest touch of the last pass bounds the next expiry. A prefix kept
  // for its probe in flight counts as oldest too, so the pass comes back
  // for it once that probe ends.
  if( now_msecs > m_prefixesExpireFromMsecs )
  {
    qint64 oldest_touched_msecs = now_msecs;
    m_prefixes.removeIf( [ this, now_msecs, &oldest_touched_msecs ]( const QHash<QString, Prefix>::iterator& it )
    {
      if( !it->probeInFlight.has_value() && now_msecs - it->touchedMsecs > m_config.prefixMemoryMaxAgeMsecs )
        return true;
      oldest_touched_msecs = std::min( oldest_touched_msecs, it->touchedMsecs );
      return false;
    } );
    m_prefixesExpireFromMsecs = oldest_touched_msecs + m_config.prefixMemoryMaxAgeMsecs;
  }

  if( m_prefixes.size() <= m_config.prefixMemoryMaxEntries )
    return;

  QList<std::pair<qint64, QString>> by_age;
  by_age.reserve( m_prefixes.size() );
  for( auto it = m_prefixes.cbegin(); it != m_prefixes.cend(); ++it )
    by_age.append( { it->touchedMsecs, it.key() } );
  std::ranges::sort( by_age );
  const qsizetype excess = m_prefixes.size() - m_config.prefixMemoryMaxEntries;
  for( qsizetype index = 0; index < excess; ++index )
    m_prefixes.remove( by_age.at( index ).second );
}
