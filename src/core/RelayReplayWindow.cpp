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

#include "RelayReplayWindow.h"

#include <algorithm>

RelayReplayWindow::RelayReplayWindow( quint64 highest_persisted ) noexcept
  : m_highest( highest_persisted )
{
}

RelayReplayWindow::Verdict RelayReplayWindow::accept( quint64 counter, int window ) noexcept
{
  if( counter == 0 )
    return Verdict::Zero;

  const quint64 width = static_cast<quint64>( std::clamp( window, 1, c_maxWindow ) );
  if( counter > m_highest )
  {
    const quint64 shift = counter - m_highest;
    m_seen = shift >= static_cast<quint64>( c_maxWindow ) ? 0 : ( m_seen << shift );
    m_seen |= 1;
    m_highest = counter;
    return Verdict::Accepted;
  }

  const quint64 distance = m_highest - counter;
  if( distance >= width )
    return Verdict::BelowWindow;
  const quint64 bit = quint64( 1 ) << distance;
  if( ( m_seen & bit ) != 0 )
    return Verdict::Seen;
  m_seen |= bit;
  return Verdict::Accepted;
}
