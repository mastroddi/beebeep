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

#include "ConsoleAuthPause.h"

#include <algorithm>

ConsoleAuthPause::ConsoleAuthPause( qint64 first_pause_ms, qint64 max_pause_ms ) noexcept
 : m_firstPauseMs( std::max<qint64>( first_pause_ms, 1 ) ),
   m_maxPauseMs( std::max( max_pause_ms, m_firstPauseMs ) )
{
}

bool ConsoleAuthPause::missed( qint64 now_ms ) noexcept
{
  const bool starts = m_currentPauseMs == 0;
  m_currentPauseMs = starts ? m_firstPauseMs : std::min( m_currentPauseMs * 2, m_maxPauseMs );
  m_pausedUntilMs = now_ms + m_currentPauseMs;
  return starts;
}

void ConsoleAuthPause::succeeded() noexcept
{
  m_currentPauseMs = 0;
  m_pausedUntilMs = 0;
}

qint64 ConsoleAuthPause::remainingMs( qint64 now_ms ) const noexcept
{
  return std::max<qint64>( m_pausedUntilMs - now_ms, 0 );
}

qint64 ConsoleAuthPause::firstPauseMs() const noexcept
{
  return m_firstPauseMs;
}

qint64 ConsoleAuthPause::maxPauseMs() const noexcept
{
  return m_maxPauseMs;
}
