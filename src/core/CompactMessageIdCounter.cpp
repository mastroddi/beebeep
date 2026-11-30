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


#include "CompactMessageIdCounter.h"

#include <limits>

CompactMessageIdCounter::CompactMessageIdCounter( quint32 next_id ) noexcept
 : m_nextId( next_id ),
   m_ceiling( next_id )
{
}

std::optional<quint32> CompactMessageIdCounter::reserve( quint32 count, qint64 clock_secs ) noexcept
{
  // The clock's seconds, when the field can hold them: one before 1970
  // counts as 0, one at or past its end (2106) is ignored -- the ceiling
  // counts on. Only ever upwards: ids reserved and not taken are skipped.
  if( clock_secs > 0 && clock_secs < static_cast<qint64>( std::numeric_limits<quint32>::max() ) && static_cast<quint32>( clock_secs ) > m_nextId )
  {
    m_nextId = static_cast<quint32>( clock_secs );
    m_ceiling = m_nextId;
  }
  if( m_ceiling - m_nextId >= count ) // unsigned: right across a wrap too
    return std::nullopt;
  m_ceiling = m_nextId + count;
  return m_ceiling;
}

quint32 CompactMessageIdCounter::take() noexcept
{
  Q_ASSERT( hasUnused() );
  return m_nextId++; // unsigned: wraps to 0 after the largest value
}
