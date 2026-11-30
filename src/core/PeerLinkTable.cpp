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

#include "PeerLinkTable.h"

#include <QSet>

#include <algorithm>
#include <utility>

void PeerLinkTable::addLink( VNumber user_id, const PeerLink& link, bool prefer_ipv6 )
{
  UserLinks& user = m_users[ user_id ];
  const auto existing = std::ranges::find( user.links, link.linkId, &PeerLink::linkId );
  if( existing != user.links.end() )
  {
    *existing = link;
    return;
  }

  const auto primary = std::ranges::find( user.links, user.primaryLinkId, &PeerLink::linkId );
  // A link that has stopped answering loses the primary to any new one:
  // a fresh link is answering by definition, and anything is better
  // than a socket nothing comes back from (see setLinkAnswering()).
  const bool primary_is_silent = primary != user.links.end() && !primary->isAnswering;
  // A dispute outranks every other rule, both ways (PeerLink::isDisputed).
  const bool dispute_decides = primary != user.links.end() && primary->isDisputed != link.isDisputed;
  // A peer that dials a path it has has likely lost it: the old link may be
  // half open, and this side may be the one that never proposes retiring it.
  const bool redials_the_path = primary != user.links.end() && !link.isBluetooth() && link.remoteAddress.isHostAddressValid()
      && primary->pathKey() == link.pathKey() && primary->staticKey == link.staticKey;
  if( primary == user.links.end() || ( dispute_decides ? primary->isDisputed
      : ( primary_is_silent || redials_the_path || link.linkClass < primary->linkClass
          || ( link.linkClass == primary->linkClass && primary->isOfOtherFamily( prefer_ipv6 ) && !link.isOfOtherFamily( prefer_ipv6 ) ) ) ) )
    user.primaryLinkId = link.linkId;
  user.links.append( link );
}

void PeerLinkTable::recordRttSample( VNumber user_id, quint64 link_id, int rtt_msecs )
{
  const auto user = m_users.find( user_id );
  if( user == m_users.end() || rtt_msecs < 0 )
    return;

  const auto link = std::ranges::find( user->links, link_id, &PeerLink::linkId );
  if( link == user->links.end() )
    return;

  link->rttMsecs = link->rttMsecs < 0.0 ? rtt_msecs : link->rttMsecs + ( rtt_msecs - link->rttMsecs ) / 8.0;
}

QList<VNumber> PeerLinkTable::onTick( bool prefer_ipv6 )
{
  QList<VNumber> changed;
  for( auto user = m_users.begin(); user != m_users.end(); ++user )
  {
    // A primary that has stopped answering hands over immediately, with
    // no hysteresis: this is not a race between two good links, it is
    // one link that has gone quiet (see setLinkAnswering()). **Only
    // then**: between two links that both answer, the RTT rule below
    // and its hysteresis are what decide, and jumping in here would
    // make a better *class* take over instantly, which addLink()'s own
    // rule deliberately does not do.
    const auto current_primary = std::ranges::find( user->links, user->primaryLinkId, &PeerLink::linkId );
    if( current_primary != user->links.end() && !current_primary->isAnswering && electPrimary( *user, prefer_ipv6 ) )
    {
      changed.append( user.key() );
      continue;
    }

    const auto primary = std::ranges::find( user->links, user->primaryLinkId, &PeerLink::linkId );
    const PeerLink* challenger = Q_NULLPTR;
    if( primary != user->links.end() && primary->rttMsecs >= 0.0 )
    {
      for( const PeerLink& link : std::as_const( user->links ) )
      {
        // A silent link never challenges: its last sample is frozen at
        // whatever it was when the peer stopped answering.
        if( !link.isAnswering )
          continue;
        // Nor does a disputed one (PeerLink::isDisputed).
        if( link.isDisputed && !primary->isDisputed )
          continue;
        if( link.linkId == primary->linkId || link.linkClass != primary->linkClass || link.rttMsecs < 0.0 || link.rttMsecs * 2.0 >= primary->rttMsecs )
          continue;
        if( challenger == Q_NULLPTR || link.rttMsecs < challenger->rttMsecs )
          challenger = &link;
      }
    }

    if( challenger == Q_NULLPTR )
    {
      user->challengerLinkId = 0;
      user->challengerTicks = 0;
      continue;
    }

    user->challengerTicks = challenger->linkId == user->challengerLinkId ? user->challengerTicks + 1 : 1;
    user->challengerLinkId = challenger->linkId;
    if( user->challengerTicks < c_rttHysteresisTicks )
      continue;

    user->primaryLinkId = challenger->linkId;
    user->challengerLinkId = 0;
    user->challengerTicks = 0;
    changed.append( user.key() );
  }
  return changed;
}

void PeerLinkTable::removeLink( VNumber user_id, quint64 link_id, bool prefer_ipv6 )
{
  const auto it = m_users.find( user_id );
  if( it == m_users.end() )
    return;

  it->links.removeIf( [ link_id ]( const PeerLink& link ) { return link.linkId == link_id; } );
  if( it->links.isEmpty() )
  {
    m_users.erase( it );
    return;
  }

  if( link_id == it->primaryLinkId )
  {
    it->primaryLinkId = 0; // so electPrimary() cannot decide the removed link is still the best
    electPrimary( *it, prefer_ipv6 );
  }
  if( link_id == it->primaryLinkId || link_id == it->challengerLinkId )
  {
    it->challengerLinkId = 0;
    it->challengerTicks = 0;
  }
}

namespace
{

/**
 * @brief The best link of a list by the ordinary rules -- class first, then the preferred address family -- among those the filters accept.
 * @return Nullptr when the filters accepted none.
 */
const PeerLink* bestLink( const QList<PeerLink>& links, bool prefer_ipv6, bool answering_only, bool undisputed_only )
{
  const auto rank = [ prefer_ipv6 ]( const PeerLink& link ) { return std::pair( link.linkClass, link.isOfOtherFamily( prefer_ipv6 ) ); };
  const PeerLink* best = Q_NULLPTR;
  for( const PeerLink& link : links )
  {
    if( ( answering_only && !link.isAnswering ) || ( undisputed_only && link.isDisputed ) )
      continue;
    if( best == Q_NULLPTR || rank( link ) < rank( *best ) )
      best = &link;
  }
  return best;
}

} // anonymous namespace

bool PeerLinkTable::electPrimary( UserLinks& user, bool prefer_ipv6 )
{
  // **Among the undisputed links, when there is any** (PeerLink::isDisputed),
  // ahead of every other rule: a disputed link is the primary only when
  // it is all there is.
  const bool undisputed_only = std::ranges::any_of( user.links, []( const PeerLink& link ) { return !link.isDisputed; } );

  // **Among the links that answer, when any of them does.** A link that
  // has stopped answering keeps its last RTT sample for ever -- it gets
  // no new ones -- so left in the running it would win challenges and
  // carry messages into a dead socket until the dead timeout.
  const PeerLink* best = bestLink( user.links, prefer_ipv6, true, undisputed_only );
  if( best == Q_NULLPTR )
  {
    // Nothing answers. **The primary is left exactly where it is** --
    // there is nowhere better to go, the links die on their own at the
    // dead timeout, and moving it among equally dead links would only
    // make the logs harder to read. The exceptions are having no
    // primary at all, which is how removeLink() asks for a fresh
    // election after taking the old one away, and a disputed primary
    // beside an undisputed link.
    const auto current = std::ranges::find( user.links, user.primaryLinkId, &PeerLink::linkId );
    if( current != user.links.end() && !( undisputed_only && current->isDisputed ) )
      return false;

    best = bestLink( user.links, prefer_ipv6, false, undisputed_only );
  }

  if( best == Q_NULLPTR || best->linkId == user.primaryLinkId )
    return false;

  user.primaryLinkId = best->linkId;
  user.challengerLinkId = 0;
  user.challengerTicks = 0;
  return true;
}

bool PeerLinkTable::setLinkAnswering( VNumber user_id, quint64 link_id, bool is_answering, bool prefer_ipv6 )
{
  const auto it = m_users.find( user_id );
  if( it == m_users.end() )
    return false;

  const auto link = std::ranges::find( it->links, link_id, &PeerLink::linkId );
  if( link == it->links.end() || link->isAnswering == is_answering )
    return false;

  link->isAnswering = is_answering;

  // **Only when the link carrying the messages is the silent one.** A
  // link going quiet beside a healthy primary changes nothing, and a
  // link coming back does not take the primary away from one that has
  // been carrying messages perfectly well -- between two links that
  // both answer, the RTT election and its hysteresis decide.
  const auto primary = std::ranges::find( it->links, it->primaryLinkId, &PeerLink::linkId );
  if( primary != it->links.end() && primary->isAnswering )
    return false;

  return electPrimary( *it, prefer_ipv6 );
}

bool PeerLinkTable::setLinkDisputed( VNumber user_id, quint64 link_id, bool is_disputed, bool prefer_ipv6 )
{
  const auto it = m_users.find( user_id );
  if( it == m_users.end() )
    return false;

  const auto link = std::ranges::find( it->links, link_id, &PeerLink::linkId );
  if( link == it->links.end() || link->isDisputed == is_disputed )
    return false;

  link->isDisputed = is_disputed;

  // Only a disputed primary moves: a link cleared of its dispute beside a
  // primary that carries messages well waits for the ordinary rules.
  const auto primary = std::ranges::find( it->links, it->primaryLinkId, &PeerLink::linkId );
  if( primary != it->links.end() && !primary->isDisputed )
    return false;

  return electPrimary( *it, prefer_ipv6 );
}

bool PeerLinkTable::hasAnsweringLink( VNumber user_id ) const
{
  const auto it = m_users.constFind( user_id );
  if( it == m_users.constEnd() )
    return false;

  return std::ranges::any_of( it->links, []( const PeerLink& link ) { return link.isAnswering; } );
}

void PeerLinkTable::removeLinks( VNumber user_id, bool bluetooth_links, bool prefer_ipv6 )
{
  const QList<PeerLink> user_links = links( user_id );
  for( const PeerLink& link : user_links )
  {
    if( link.isBluetooth() == bluetooth_links )
      removeLink( user_id, link.linkId, prefer_ipv6 );
  }
}

void PeerLinkTable::removeUser( VNumber user_id )
{
  m_users.remove( user_id );
}

QList<PeerLink> PeerLinkTable::links( VNumber user_id ) const
{
  return m_users.value( user_id ).links;
}

quint64 PeerLinkTable::primaryLinkId( VNumber user_id ) const
{
  return m_users.value( user_id ).primaryLinkId;
}

bool PeerLinkTable::hasLinks( VNumber user_id ) const
{
  return m_users.contains( user_id );
}

QList<VNumber> PeerLinkTable::userIds() const
{
  return m_users.keys();
}
