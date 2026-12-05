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


#include "SmartNewestPace.h"

#include <algorithm>

void SmartNewestPace::setLimits( int count, int window_msecs ) noexcept
{
  m_count = std::max( 1, count );
  m_windowMsecs = std::max( 1, window_msecs );
}

bool SmartNewestPace::admits( VNumber user_id, const QByteArray& bytes, qint64 now_msecs )
{
  Window& window = m_windows[ user_id ];
  if( window.applied == 0 || now_msecs - window.startMsecs >= m_windowMsecs )
  {
    // A new window: this one is its first, and anything still waiting from the last is older than it.
    window = Window{ now_msecs, 1, std::nullopt };
    return true;
  }
  if( window.applied < m_count )
  {
    ++window.applied;
    return true;
  }
  window.waiting = bytes; // the newest replaces whatever waited
  return false;
}

QList<QPair<VNumber, QByteArray>> SmartNewestPace::takeDue( qint64 now_msecs )
{
  QList<QPair<VNumber, QByteArray>> due;
  for( auto it = m_windows.begin(); it != m_windows.end(); ++it )
  {
    Window& window = it.value();
    if( !window.waiting.has_value() || now_msecs - window.startMsecs < m_windowMsecs )
      continue;
    due.append( { it.key(), *window.waiting } );
    window = Window{ now_msecs, 1, std::nullopt };
  }
  return due;
}

void SmartNewestPace::forget( VNumber user_id )
{
  m_windows.remove( user_id );
}

qsizetype SmartNewestPace::waitingCount() const
{
  return std::ranges::count_if( m_windows, []( const Window& window ) { return window.waiting.has_value(); } );
}
