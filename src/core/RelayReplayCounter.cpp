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

#include "RelayReplayCounter.h"

#include <algorithm>
#include <limits>

namespace
{

constexpr quint32 c_largest = std::numeric_limits<quint32>::max();

[[nodiscard]] quint32 afterOne( quint32 value ) noexcept
{
  return value == c_largest ? c_largest : value + 1;
}

[[nodiscard]] quint32 startHigh( qint64 now_epoch_secs, quint32 persisted_high ) noexcept
{
  const quint32 clock_high = static_cast<quint32>( std::clamp<qint64>( now_epoch_secs, 0, c_largest ) );
  return std::max( clock_high, afterOne( persisted_high ) );
}

} // anonymous namespace

RelayReplayCounter::RelayReplayCounter( qint64 now_epoch_secs, quint32 persisted_high, quint32 first_sequence ) noexcept
  : m_high( startHigh( now_epoch_secs, persisted_high ) )
  , m_firstSequence( first_sequence )
{
}

quint64 RelayReplayCounter::next( const QUuid& recipient_uuid, bool* high_moved )
{
  if( high_moved != nullptr )
    *high_moved = false;

  quint32 sequence = m_sequences.value( recipient_uuid, m_firstSequence );
  if( sequence == c_largest && m_high != c_largest )
  {
    // Every counter of the next high half is above every one of this.
    m_high = afterOne( m_high );
    m_sequences.clear();
    m_firstSequence = 0; // from 1 under the new high half, whatever a test started it at
    sequence = 0;
    if( high_moved != nullptr )
      *high_moved = true;
  }
  if( sequence < c_largest )
    ++sequence;
  m_sequences.insert( recipient_uuid, sequence );
  return ( static_cast<quint64>( m_high ) << 32 ) | sequence;
}
