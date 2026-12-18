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

#include "SmartSearchingLine.h"

#include <utility>

SmartSearchingLine::SmartSearchingLine( qint64 minimum_on_msecs ) noexcept
 : m_minimumOnMsecs( minimum_on_msecs )
{
}

bool SmartSearchingLine::start( qint64 now_msecs ) noexcept
{
  const bool was_off = !m_on;
  m_on = true;
  m_startedAtMsecs = now_msecs;
  return was_off;
}

bool SmartSearchingLine::evaluate( qint64 now_msecs, bool reachable_set_quiet ) noexcept
{
  if( !m_on || !reachable_set_quiet || now_msecs - m_startedAtMsecs < m_minimumOnMsecs )
    return false;

  m_on = false;
  return true;
}

bool SmartSearchingLine::stop() noexcept
{
  return std::exchange( m_on, false );
}
