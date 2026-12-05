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



#include "CircleNameCount.h"

#include <QHash>
#include <QMap>

#include <algorithm>

QList<CircleNameCount> CircleNameCount::countAll( const QList<CircleList>& lists )
{
  // key -> spelling -> lists writing it so
  QHash<QString, QMap<QString, int>> spellings;
  for( const CircleList& list : lists )
  {
    for( const CircleName& name : list.names() )
      ++spellings[ name.key() ][ name.text() ];
  }

  QList<CircleNameCount> result;
  result.reserve( spellings.size() );
  for( const QMap<QString, int>& by_spelling : std::as_const( spellings ) )
  {
    CircleNameCount name;
    int most_written = 0;
    for( auto it = by_spelling.cbegin(); it != by_spelling.cend(); ++it )
    {
      name.count += it.value();
      if( it.value() > most_written ) // in QString order: the first of two as common wins
      {
        most_written = it.value();
        name.text = it.key();
      }
    }
    result.append( name );
  }
  std::ranges::sort( result, []( const CircleNameCount& one, const CircleNameCount& other )
  {
    return one.count != other.count ? one.count > other.count : one.text < other.text;
  } );
  return result;
}
