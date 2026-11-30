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
#include "SmartLanFromBluetooth.h"

#include <algorithm>

void SmartLanFromBluetooth::setRetryMsecs( qint64 retry_msecs ) noexcept
{
  m_retryMsecs = retry_msecs;
}

QList<SmartLanFromBluetooth::Decision> SmartLanFromBluetooth::decide( VNumber user_id, const Facts& facts, qint64 now_msecs )
{
  QList<Decision> decisions;
  decisions.reserve( facts.peerEndpoints.size() );
  for( const LanEndpoint& endpoint : facts.peerEndpoints )
  {
    Decision decision{ endpoint, Verdict::Dial };
    const bool same_network = ( !endpoint.networkId.isEmpty() && facts.ownNetworkIds.contains( endpoint.networkId ) )
                              || isOnOwnSubnet( endpoint.address, facts.ownAddresses );
    const QString key = keyOf( endpoint.address, endpoint.port );
    if( facts.peerHasNetworkLink )
      decision.verdict = Verdict::AlreadyLinked;
    else if( !same_network )
      decision.verdict = Verdict::OtherNetwork;
    else if( const std::optional<Attempt> attempt = attemptOf( user_id, key ); attempt.has_value() )
      decision.verdict = attempt->failed ? Verdict::Unreachable : Verdict::Pending;
    else
      m_attempts[ user_id ].insert( key, Attempt{ now_msecs, false } );
    decisions.append( decision );
  }
  return decisions;
}

QList<VNumber> SmartLanFromBluetooth::noteDialFailed( const QHostAddress& address, quint16 port, qint64 now_msecs )
{
  const QString key = keyOf( address, port );
  QList<VNumber> peers;
  for( auto peer = m_attempts.begin(); peer != m_attempts.end(); ++peer )
  {
    const auto attempt = peer->find( key );
    if( attempt == peer->end() )
      continue;
    *attempt = Attempt{ now_msecs, true }; // the time starts again from the failure
    peers.append( peer.key() );
  }
  return peers;
}

bool SmartLanFromBluetooth::noteLinked( VNumber user_id )
{
  return m_attempts.remove( user_id );
}

void SmartLanFromBluetooth::forgetPeer( VNumber user_id )
{
  m_attempts.remove( user_id );
}

void SmartLanFromBluetooth::forgetAll()
{
  m_attempts.clear();
}

QList<VNumber> SmartLanFromBluetooth::takeDueForRetry( qint64 now_msecs )
{
  QList<VNumber> due;
  for( auto peer = m_attempts.begin(); peer != m_attempts.end(); )
  {
    const qsizetype before = peer->size();
    peer->removeIf( [ this, now_msecs ]( const auto& attempt ) { return attempt.value().atMsecs + m_retryMsecs <= now_msecs; } );
    if( peer->size() != before )
      due.append( peer.key() );
    peer = peer->isEmpty() ? m_attempts.erase( peer ) : std::next( peer );
  }
  return due;
}

bool SmartLanFromBluetooth::isOnOwnSubnet( const QHostAddress& address, const QList<QNetworkAddressEntry>& own_addresses )
{
  return std::ranges::any_of( own_addresses, [ &address ]( const QNetworkAddressEntry& own )
  {
    return own.prefixLength() >= 0 && address.protocol() == own.ip().protocol() && address.isInSubnet( own.ip(), own.prefixLength() );
  } );
}

std::optional<SmartLanFromBluetooth::Attempt> SmartLanFromBluetooth::attemptOf( VNumber user_id, const QString& key ) const
{
  const auto peer = m_attempts.constFind( user_id );
  if( peer == m_attempts.constEnd() )
    return std::nullopt;
  const auto attempt = peer->constFind( key );
  return attempt == peer->constEnd() ? std::nullopt : std::optional<Attempt>( *attempt );
}

QString SmartLanFromBluetooth::keyOf( const QHostAddress& address, quint16 port )
{
  return address.toString() + QLatin1Char( '/' ) + QString::number( port );
}
