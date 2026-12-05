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

#include "SmartLegacyBeep.h"

#include <QRandomGenerator>

#include <algorithm>

void SmartLegacyBeep::setConfig( int period_secs, int jitter_min_percent )
{
  m_periodSecs = std::max( 0, period_secs );
  m_jitterMinPercent = std::clamp( jitter_min_percent, 1, 100 );
  drawNextWait();
}

void SmartLegacyBeep::restart()
{
  drawNextWait();
}

bool SmartLegacyBeep::onTick()
{
  if( m_ticksLeft < 0 )
    return false;
  if( --m_ticksLeft > 0 )
    return false;
  drawNextWait();
  return true;
}

void SmartLegacyBeep::noteOldDatagramFrom( const NetworkAddress& address )
{
  const QString key = address.toString();
  if( m_nativeSources.contains( key ) || m_oldSources.size() >= c_maxOldSources )
    return;
  m_oldSources.insert( key );
}

void SmartLegacyBeep::noteNativeAnnounceFrom( const NetworkAddress& address )
{
  const QString key = address.toString();
  m_oldSources.remove( key );
  if( m_nativeSources.size() < c_maxNativeSources )
    m_nativeSources.insert( key );
}

void SmartLegacyBeep::forgetHeard()
{
  m_oldSources.clear();
  m_nativeSources.clear();
}

void SmartLegacyBeep::drawNextWait()
{
  if( m_periodSecs <= 0 )
  {
    m_ticksLeft = -1;
    return;
  }
  const int shortest = std::max( 1, m_periodSecs * m_jitterMinPercent / 100 );
  m_ticksLeft = shortest >= m_periodSecs ? m_periodSecs : static_cast<int>( QRandomGenerator::global()->bounded( shortest, m_periodSecs + 1 ) );
}
