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


#include "AnnounceCounter.h"

#include <algorithm>
#include <limits>

namespace
{

constexpr quint32 c_largest = std::numeric_limits<quint32>::max();

[[nodiscard]] quint32 startHigh( qint64 now_epoch_secs, quint32 persisted_high ) noexcept
{
  const quint32 clock_high = static_cast<quint32>( std::clamp<qint64>( now_epoch_secs, 0, c_largest ) );
  const quint32 after_persisted = persisted_high == c_largest ? c_largest : persisted_high + 1;
  return std::max( clock_high, after_persisted );
}

} // anonymous namespace

AnnounceCounter::AnnounceCounter( qint64 now_epoch_secs, quint32 persisted_high ) noexcept
 : m_high( startHigh( now_epoch_secs, persisted_high ) )
{
}

quint64 AnnounceCounter::next() noexcept
{
  if( m_sequence < c_largest )
    ++m_sequence;
  return last();
}

quint64 AnnounceCounter::last() const noexcept
{
  if( m_sequence == 0 )
    return 0;
  return ( static_cast<quint64>( m_high ) << 32 ) | m_sequence;
}
