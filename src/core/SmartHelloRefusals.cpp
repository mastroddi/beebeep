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

#include "SmartHelloRefusals.h"

#include <algorithm>

SmartHelloRefusals::Verdict SmartHelloRefusals::noteRefused( const QHostAddress& host, qint64 now_msecs, const Params& params )
{
  auto it = m_windows.find( host );
  if( it == m_windows.end() )
  {
    if( m_windows.size() >= std::max( params.maxHosts, 1 ) )
      evictOne( now_msecs, params );
    it = m_windows.insert( host, Window{ now_msecs, 0 } );
  }
  else if( now_msecs - it->startMsecs >= params.windowMsecs )
  {
    *it = Window{ now_msecs, 0 };
  }

  ++it->count;
  Verdict verdict;
  verdict.count = it->count;
  verdict.isWarning = params.warnCount > 0 && it->count == params.warnCount;
  return verdict;
}

bool SmartHelloRefusals::isInsisting( const QHostAddress& host, qint64 now_msecs, const Params& params ) const
{
  if( params.warnCount <= 0 )
    return false;
  const auto it = m_windows.constFind( host );
  return it != m_windows.cend() && now_msecs - it->startMsecs < params.windowMsecs && it->count >= params.warnCount;
}

void SmartHelloRefusals::evictOne( qint64 now_msecs, const Params& params )
{
  auto oldest = m_windows.begin();
  for( auto it = m_windows.begin(); it != m_windows.end(); ++it )
  {
    if( now_msecs - it->startMsecs >= params.windowMsecs )
    {
      m_windows.erase( it );
      return;
    }
    if( it->startMsecs < oldest->startMsecs )
      oldest = it;
  }
  if( oldest != m_windows.end() )
    m_windows.erase( oldest );
}
