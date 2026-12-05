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


#include "SmartAnswerBudget.h"

#include <algorithm>

void SmartAnswerBudget::setLimits( int per_source, qint64 window_msecs, int sources_max )
{
  m_perSource = std::max( 1, per_source );
  m_windowMsecs = std::max<qint64>( 1, window_msecs );
  m_sourcesMax = std::max( 1, sources_max );
}

bool SmartAnswerBudget::takes( const QHostAddress& source, qint64 now_msecs )
{
  auto it = m_answeredAt.find( source );
  if( it == m_answeredAt.end() && m_answeredAt.size() >= m_sourcesMax )
  {
    forgetExpired( now_msecs );
    if( m_answeredAt.size() >= m_sourcesMax )
      return false;
    it = m_answeredAt.end();
  }
  if( it != m_answeredAt.end() )
  {
    it->removeIf( [ this, now_msecs ]( qint64 at ) { return now_msecs - at >= m_windowMsecs; } );
    if( it->size() >= m_perSource )
      return false;
    it->append( now_msecs );
    return true;
  }
  m_answeredAt.insert( source, { now_msecs } );
  return true;
}

void SmartAnswerBudget::clear() noexcept
{
  m_answeredAt.clear();
}

void SmartAnswerBudget::forgetExpired( qint64 now_msecs )
{
  for( auto it = m_answeredAt.begin(); it != m_answeredAt.end(); )
  {
    it->removeIf( [ this, now_msecs ]( qint64 at ) { return now_msecs - at >= m_windowMsecs; } );
    it = it->isEmpty() ? m_answeredAt.erase( it ) : std::next( it );
  }
}
