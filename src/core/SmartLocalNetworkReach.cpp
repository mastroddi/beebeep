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

#include "SmartLocalNetworkReach.h"

#include <algorithm>

bool SmartLocalNetworkReach::noteRound( const DiscoveryWriteCounts& counts, qint64 now_msecs, const Params& params )
{
  if( counts.tried <= 0 || counts.sent > 0 || counts.unreachable < counts.tried )
  {
    // Nothing to write to, one write that went, or a failure of another kind: no refusal.
    m_failingRounds = 0;
    return clear();
  }

  if( !counts.lastErrorText.isEmpty() )
    m_lastErrorText = counts.lastErrorText;
  if( m_failingRounds == 0 )
    m_firstFailingMsecs = now_msecs;
  ++m_failingRounds;
  if( m_refused || m_failingRounds < std::max( params.rounds, 1 ) || now_msecs - m_firstFailingMsecs < params.msecs )
    return false;
  m_refused = true;
  return true;
}

bool SmartLocalNetworkReach::clear()
{
  m_failingRounds = 0;
  if( !m_refused )
    return false;
  m_refused = false;
  return true;
}
