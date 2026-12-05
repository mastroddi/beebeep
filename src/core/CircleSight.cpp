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


#include "CircleSight.h"
#include "CircleToken.h"

bool CircleSight::accepts( const Facts& me, const Facts& other )
{
  if( me.nodeClass == NodeClass::Relay || other.nodeClass == NodeClass::Relay )
    return true;
  // Only the first ten of each list count (CircleList::announced()): the ones an Announce carries, so the link and the Announce agree.
  const CircleList mine = me.circles.announced();
  return mine.isEmpty() || mine.shares( other.circles.announced() );
}

bool CircleSight::inSight( const Facts& one, const Facts& other )
{
  return accepts( one, other ) && accepts( other, one );
}

bool CircleSight::inSight( const Facts& me, const HeardFacts& other )
{
  if( me.nodeClass == NodeClass::Relay || other.nodeClass == NodeClass::Relay )
    return true;
  const bool shares_one = !other.sharedWithMe.isEmpty();
  const bool i_accept = me.circles.announced().isEmpty() || shares_one;
  const bool it_accepts = other.circleCount == 0 || shares_one;
  return i_accept && it_accepts;
}

CircleSight::HeardFacts CircleSight::heard( const CircleList& mine, const QList<QByteArray>& tokens, const QByteArray& announce_id, bool relay )
{
  HeardFacts facts;
  facts.sharedWithMe = CircleToken::sharedBy( mine.announced(), tokens, announce_id );
  facts.circleCount = static_cast<int>( tokens.size() );
  facts.nodeClass = relay ? NodeClass::Relay : NodeClass::Standard;
  return facts;
}
