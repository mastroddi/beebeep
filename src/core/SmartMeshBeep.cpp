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

#include "SmartMeshBeep.h"

#include <algorithm>

SmartMeshBeep::SmartMeshBeep( int burst, qint64 refill_msecs ) noexcept
{
  setLimits( burst, refill_msecs );
  m_creditMsecs = qint64( m_burst ) * m_refillMsecs;
}

void SmartMeshBeep::setLimits( int burst, qint64 refill_msecs ) noexcept
{
  m_burst = std::max( 1, burst );
  m_refillMsecs = std::max<qint64>( 1, refill_msecs );
  m_creditMsecs = std::min( m_creditMsecs, qint64( m_burst ) * m_refillMsecs );
}

bool SmartMeshBeep::canMatter( const Facts& facts ) noexcept
{
  return facts.takesPart && facts.onTheAir && ( facts.someoneOnlyOverMesh || facts.meshOnlyLinkUp );
}

qint64 SmartMeshBeep::creditAt( qint64 now_msecs ) const noexcept
{
  if( m_lastMsecs < 0 || now_msecs <= m_lastMsecs )
    return m_creditMsecs;
  return std::min( m_creditMsecs + ( now_msecs - m_lastMsecs ), qint64( m_burst ) * m_refillMsecs );
}

bool SmartMeshBeep::wouldAdmit( const Facts& facts, qint64 now_msecs ) const noexcept
{
  return canMatter( facts ) && creditAt( now_msecs ) >= m_refillMsecs;
}

bool SmartMeshBeep::admit( const Facts& facts, qint64 now_msecs ) noexcept
{
  m_creditMsecs = creditAt( now_msecs );
  m_lastMsecs = std::max( m_lastMsecs, now_msecs );
  if( !canMatter( facts ) || m_creditMsecs < m_refillMsecs )
    return false;
  m_creditMsecs -= m_refillMsecs;
  return true;
}
