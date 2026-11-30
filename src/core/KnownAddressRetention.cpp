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

#include "KnownAddressRetention.h"
#include "NetworkAddress.h"

#include <QHash>

#include <algorithm>

namespace
{
/** @brief True when a was reached more recently than b; an unknown time is the oldest. */
bool reachedLater( const KnownAddress& a, const KnownAddress& b )
{
  if( !a.lastConnectedAt.isValid() )
    return false;
  if( !b.lastConnectedAt.isValid() )
    return true;
  return a.lastConnectedAt > b.lastConnectedAt;
}

/** @brief True when the two describe the same row, whatever its name, time and origin. */
bool sameRow( const KnownAddress& a, const KnownAddress& b )
{
  return a.userUuid == b.userUuid && a.networkAddress == b.networkAddress;
}
} // namespace

KnownAddressRetention::KnownAddressRetention( int networks_per_user_max, int max_age_days ) noexcept
 : m_networksPerUserMax( std::max( 1, networks_per_user_max ) ),
   m_maxAgeDays( std::max( 1, max_age_days ) )
{
}

QString KnownAddressRetention::networkKey( const QHostAddress& address )
{
  const QHostAddress plain = NetworkAddress::normalizedHostAddress( address );
  if( plain.isNull() )
    return QString();

  if( plain.protocol() == QAbstractSocket::IPv4Protocol )
    return QHostAddress( plain.toIPv4Address() & 0xFFFFFF00u ).toString() + QStringLiteral( "/24" );

  Q_IPV6ADDR bytes = plain.toIPv6Address();
  for( int i = 8; i < 16; ++i )
    bytes[ i ] = 0;
  QHostAddress prefix( bytes );
  prefix.setScopeId( plain.scopeId() );
  return prefix.toString() + QStringLiteral( "/64" );
}

KnownAddressRetention::Verdict KnownAddressRetention::judge( const QList<KnownAddress>& rows, const QDateTime& now ) const
{
  // Grouped in first-seen order, so a verdict reads in the order it was asked.
  QList<QUuid> peers;
  QHash<QUuid, QList<KnownAddress>> rows_by_peer;
  for( const KnownAddress& row : rows )
  {
    if( !rows_by_peer.contains( row.userUuid ) )
      peers.append( row.userUuid );
    rows_by_peer[ row.userUuid ].append( row );
  }

  Verdict verdict;
  for( const QUuid& peer : peers )
    judgeOnePeer( rows_by_peer.value( peer ), now, verdict );
  return verdict;
}

void KnownAddressRetention::judgeOnePeer( const QList<KnownAddress>& rows, const QDateTime& now, Verdict& verdict ) const
{
  // One winner per network, carrying what the losers knew.
  QList<QString> networks;
  QHash<QString, KnownAddress> winner_by_network;
  QHash<QString, KnownAddress> named_by_network;
  QHash<QString, bool> by_hand_by_network;
  for( const KnownAddress& row : rows )
  {
    const QString network = networkKey( row.networkAddress.hostAddress() );
    if( !winner_by_network.contains( network ) )
    {
      networks.append( network );
      winner_by_network.insert( network, row );
    }
    else if( reachedLater( row, winner_by_network.value( network ) ) )
    {
      verdict.removed.append( winner_by_network.value( network ) );
      winner_by_network.insert( network, row );
    }
    else
    {
      verdict.removed.append( row );
    }

    if( !row.hostName.isEmpty() && ( !named_by_network.contains( network ) || reachedLater( row, named_by_network.value( network ) ) ) )
      named_by_network.insert( network, row );
    if( row.origin == KnownAddress::Origin::ByHand )
      by_hand_by_network.insert( network, true );
  }

  QList<KnownAddress> learned;
  for( const QString& network : std::as_const( networks ) )
  {
    const KnownAddress judged = winner_by_network.value( network );
    KnownAddress winner = judged;
    if( winner.hostName.isEmpty() && named_by_network.contains( network ) )
      winner.hostName = named_by_network.value( network ).hostName;
    if( by_hand_by_network.value( network, false ) )
      winner.origin = KnownAddress::Origin::ByHand;
    const bool changed = winner.hostName != judged.hostName || winner.origin != judged.origin;

    if( winner.origin == KnownAddress::Origin::ByHand )
    {
      verdict.kept.append( winner );
      if( changed )
        verdict.changed.append( winner );
      continue;
    }

    const bool expired = now.isValid()
                         && ( !winner.lastConnectedAt.isValid() || winner.lastConnectedAt < now.addDays( -m_maxAgeDays ) );
    if( expired )
    {
      verdict.removed.append( judged );
      continue;
    }

    learned.append( winner );
    if( changed )
      verdict.changed.append( winner );
  }

  std::stable_sort( learned.begin(), learned.end(), reachedLater );
  for( qsizetype i = 0; i < learned.size(); ++i )
  {
    if( i < m_networksPerUserMax )
    {
      verdict.kept.append( learned.at( i ) );
      continue;
    }

    verdict.removed.append( learned.at( i ) );
    verdict.changed.removeIf( [ &row = learned.at( i ) ]( const KnownAddress& candidate ) { return sameRow( candidate, row ); } );
  }
}
