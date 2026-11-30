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

#include "SmartNewcomerDials.h"

#include <algorithm>

bool SmartNewcomerDials::take( qint64 now_msecs, int in_flight, int burst, int per_second, int max_in_flight )
{
  const double capacity = std::max( burst, 1 );
  if( m_tokens < 0.0 )
  {
    m_tokens = capacity;
    m_lastMsecs = now_msecs;
  }
  else if( now_msecs > m_lastMsecs )
  {
    m_tokens = std::min( capacity, m_tokens + ( now_msecs - m_lastMsecs ) * std::max( per_second, 0 ) / 1000.0 );
    m_lastMsecs = now_msecs;
  }
  if( in_flight >= max_in_flight || m_tokens < 1.0 )
    return false;
  m_tokens -= 1.0;
  return true;
}
