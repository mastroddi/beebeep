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


#include "GroupSightRule.h"

bool GroupSightRule::together( bool admin_has_circles, const CircleList& a, const CircleList& b )
{
  return !admin_has_circles || a.shares( b );
}

std::optional<VNumber> GroupSightRule::blockerOf( bool admin_has_circles, const Person& candidate, const QList<Person>& members )
{
  for( const Person& member : members )
  {
    if( member.id != candidate.id && !together( admin_has_circles, candidate.shared, member.shared ) )
      return member.id;
  }
  return std::nullopt;
}

QList<std::pair<VNumber, VNumber>> GroupSightRule::pairsApart( bool admin_has_circles, const QList<Person>& members )
{
  QList<std::pair<VNumber, VNumber>> pairs;
  if( !admin_has_circles )
    return pairs;
  for( qsizetype i = 0; i < members.size(); ++i )
  {
    for( qsizetype j = i + 1; j < members.size(); ++j )
    {
      if( !together( admin_has_circles, members.at( i ).shared, members.at( j ).shared ) )
        pairs.append( { members.at( i ).id, members.at( j ).id } );
    }
  }
  return pairs;
}
