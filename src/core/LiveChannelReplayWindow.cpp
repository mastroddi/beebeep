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


#include "LiveChannelReplayWindow.h"

#include <algorithm>

LiveChannelReplayWindow::LiveChannelReplayWindow( int size )
 : m_seen( std::max( size, 1 ), false )
{
}

LiveChannelReplayWindow::Verdict LiveChannelReplayWindow::check( quint32 sequence ) const
{
  if( sequence == 0 )
    return Verdict::Late;
  if( sequence > m_highest )
    return Verdict::New;
  if( m_highest - sequence >= static_cast<quint32>( m_seen.size() ) )
    return Verdict::Late;
  return m_seen.testBit( slotOf( sequence ) ) ? Verdict::Duplicate : Verdict::OutOfOrder;
}

LiveChannelReplayWindow::Verdict LiveChannelReplayWindow::accept( quint32 sequence )
{
  const Verdict verdict = check( sequence );
  switch( verdict )
  {
  case Verdict::New:
  {
    const quint32 advance = m_highest == 0 ? 0 : sequence - m_highest;
    if( m_highest == 0 || advance >= static_cast<quint32>( m_seen.size() ) )
    {
      m_seen.fill( false );
    }
    else
    {
      // The slots the window slides over belong to sequences nobody sent yet: cleared before they are reused.
      for( quint32 skipped = m_highest + 1; skipped < sequence; ++skipped )
        m_seen.clearBit( slotOf( skipped ) );
    }
    if( m_highest == 0 )
      m_first = sequence;
    m_highest = sequence;
    m_seen.setBit( slotOf( sequence ) );
    ++m_accepted;
    break;
  }
  case Verdict::OutOfOrder:
    m_seen.setBit( slotOf( sequence ) );
    m_first = std::min( m_first, sequence );
    ++m_accepted;
    break;
  case Verdict::Duplicate:
  case Verdict::Late:
    break;
  }
  return verdict;
}

quint64 LiveChannelReplayWindow::lost() const noexcept
{
  if( m_highest == 0 )
    return 0;
  const quint64 expected = static_cast<quint64>( m_highest ) - m_first + 1;
  return expected > m_accepted ? expected - m_accepted : 0;
}
