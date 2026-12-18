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

#include "SmartPresenceSlots.h"

#include <QSet>

#include <algorithm>

QList<QUuid> SmartPresenceSlots::choose( const QList<Candidate>& candidates, quint64 rotation, int slot_count )
{
  QList<QUuid> queued;
  QList<QUuid> favourites;
  QList<QUuid> others;
  QList<Candidate> met;
  QSet<QUuid> seen;
  for( const Candidate& candidate : candidates )
  {
    if( candidate.uuid.isNull() || seen.contains( candidate.uuid ) )
      continue;
    seen.insert( candidate.uuid );
    if( candidate.hasQueuedMessages )
      queued.append( candidate.uuid );
    else if( candidate.isFavourite )
      favourites.append( candidate.uuid );
    else if( candidate.isMet )
      met.append( candidate );
    else
      others.append( candidate.uuid );
  }

  QList<QUuid> chosen;
  for( QList<QUuid>* tier : { &queued, &favourites, &others } )
  {
    const qsizetype free_slots = slot_count - chosen.size();
    if( free_slots <= 0 )
      break;

    std::ranges::sort( *tier );
    if( tier->size() <= free_slots )
    {
      chosen.append( *tier );
      continue;
    }
    // The tier that does not fit: a window of free_slots, moved by as
    // much at each rotation, wrapping around.
    const qsizetype start = static_cast<qsizetype>( ( rotation * static_cast<quint64>( free_slots ) ) % static_cast<quint64>( tier->size() ) );
    for( qsizetype i = 0; i < free_slots; ++i )
      chosen.append( tier->at( ( start + i ) % tier->size() ) );
  }
  std::ranges::sort( met, []( const Candidate& left, const Candidate& right )
  {
    return left.lastConnectionMsecs != right.lastConnectionMsecs ? left.lastConnectionMsecs > right.lastConnectionMsecs : left.uuid < right.uuid;
  } );
  for( const Candidate& candidate : met )
  {
    if( chosen.size() >= slot_count )
      break;
    chosen.append( candidate.uuid );
  }
  return chosen;
}
