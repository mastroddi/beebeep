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



#include "ByteTokenBucket.h"

#include <algorithm>

ByteTokenBucket::ByteTokenBucket( qint64 burst_bytes, qint64 bytes_per_sec, qint64 now_msecs ) noexcept
  : m_burstBytes( std::max<qint64>( burst_bytes, 0 ) )
  , m_bytesPerSec( std::max<qint64>( bytes_per_sec, 0 ) )
  , m_milliBytes( m_burstBytes * 1000 )
  , m_lastMsecs( now_msecs )
{
}

void ByteTokenBucket::refill( qint64 now_msecs ) noexcept
{
  if( now_msecs <= m_lastMsecs )
    return; // the same moment, or a clock that went back
  const qint64 elapsed_msecs = now_msecs - m_lastMsecs;
  m_lastMsecs = now_msecs;
  const qint64 room = m_burstBytes * 1000 - m_milliBytes;
  // bytes a second times milliseconds is thousandths of a byte; bounded by the room before it can overflow.
  const qint64 gained = m_bytesPerSec == 0 ? 0 : ( elapsed_msecs >= room / m_bytesPerSec + 1 ? room : elapsed_msecs * m_bytesPerSec );
  m_milliBytes += std::min( gained, room );
}

bool ByteTokenBucket::tryTake( qint64 bytes, qint64 now_msecs ) noexcept
{
  refill( now_msecs );
  if( bytes < 0 || bytes > m_milliBytes / 1000 )
    return false;
  m_milliBytes -= bytes * 1000;
  return true;
}

void ByteTokenBucket::setLimits( qint64 burst_bytes, qint64 bytes_per_sec ) noexcept
{
  m_burstBytes = std::max<qint64>( burst_bytes, 0 );
  m_bytesPerSec = std::max<qint64>( bytes_per_sec, 0 );
  m_milliBytes = std::min( m_milliBytes, m_burstBytes * 1000 );
}

qint64 ByteTokenBucket::available( qint64 now_msecs ) noexcept
{
  refill( now_msecs );
  return m_milliBytes / 1000;
}
