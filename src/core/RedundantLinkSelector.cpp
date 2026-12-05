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

#include "RedundantLinkSelector.h"

#include <QHash>
#include <QSet>

#include <algorithm>

namespace
{

/** @brief Scopes key (a path or an interface) to the static key the link proved: two installations presenting one uuid are two peers, never redundant with each other. */
QString perStaticKey( const QString& key, const PeerLink& link )
{
  return key + QLatin1Char( '|' ) + QString::fromLatin1( link.staticKey.toHex() );
}

/** @brief Appends to retired the links of kept, one key's, beyond max_links_per_peer: the worst classes first, then the other family, then the newest. */
void retireBeyondTheCap( QList<PeerLink>& kept, int max_links_per_peer, bool prefer_ipv6, QList<quint64>& retired )
{
  std::ranges::sort( kept, [ prefer_ipv6 ]( const PeerLink& a, const PeerLink& b )
  {
    if( a.linkClass != b.linkClass )
      return a.linkClass < b.linkClass;
    if( a.isOfOtherFamily( prefer_ipv6 ) != b.isOfOtherFamily( prefer_ipv6 ) )
      return b.isOfOtherFamily( prefer_ipv6 );
    return a.linkId < b.linkId;
  } );
  for( qsizetype i = std::max( 0, max_links_per_peer ); i < kept.size(); ++i )
    retired.append( kept.at( i ).linkId );
}

} // anonymous namespace

QList<quint64> RedundantLinkSelector::linksToRetire( const QList<PeerLink>& links, int max_links_per_peer, bool prefer_ipv6 )
{
  QList<quint64> retired;

  // An interface no one owns (empty name) says nothing about a shared wire.
  QSet<QString> interfaces_with_preferred_family;
  for( const PeerLink& link : links )
  {
    if( !link.interfaceName.isEmpty() && link.remoteAddress.isHostAddressValid() && !link.isOfOtherFamily( prefer_ipv6 ) )
      interfaces_with_preferred_family.insert( perStaticKey( link.interfaceName, link ) );
  }

  QHash<QString, PeerLink> best_per_path;
  for( const PeerLink& link : links )
  {
    if( link.isOfOtherFamily( prefer_ipv6 ) && interfaces_with_preferred_family.contains( perStaticKey( link.interfaceName, link ) ) )
    {
      retired.append( link.linkId );
      continue;
    }

    const QString path = perStaticKey( link.pathKey(), link );
    const auto it = best_per_path.find( path );
    if( it == best_per_path.end() )
    {
      best_per_path.insert( path, link );
    }
    else if( link.upOrder != it->upOrder ? link.upOrder > it->upOrder : link.linkId < it->linkId )
    {
      retired.append( it->linkId );
      *it = link;
    }
    else
    {
      retired.append( link.linkId );
    }
  }

  // **Deliberately a cap per installation**: links proving one static key
  // never cost another key a place, or an impostor presenting a uuid with
  // another key could push its real holder's links out of the cap.
  QHash<QByteArray, QList<PeerLink>> kept_per_key;
  for( const PeerLink& link : std::as_const( best_per_path ) )
    kept_per_key[ link.staticKey ].append( link );
  for( QList<PeerLink>& kept : kept_per_key )
    retireBeyondTheCap( kept, max_links_per_peer, prefer_ipv6, retired );

  return retired;
}
