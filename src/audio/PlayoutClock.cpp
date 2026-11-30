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

#include "PlayoutClock.h"

#include <QTimer>

#include <algorithm>
#include <cmath>

PlayoutClock::PlayoutClock( int period_msecs, bool paced, AudioPreciseClock clock, QObject* parent )
 : QObject( parent ),
   m_periodMsecs( std::max( 1, period_msecs ) ),
   m_clock( std::move( clock ) )
{
  setObjectName( QStringLiteral( "PlayoutClock" ) );
  if( paced )
  {
    mp_timer = new QTimer( this );
    mp_timer->setTimerType( Qt::PreciseTimer );
    mp_timer->setSingleShot( true );
    connect( mp_timer, &QTimer::timeout, this, &PlayoutClock::pump );
  }
}

void PlayoutClock::start( TickHandler handler )
{
  m_handler = std::move( handler );
  m_startMsecs = m_clock();
  m_scheduled = 0;
  m_active = true;
  pump();
}

void PlayoutClock::stop()
{
  if( mp_timer )
    mp_timer->stop();
  m_active = false;
  m_handler = nullptr;
}

void PlayoutClock::pump()
{
  if( !m_active )
    return;
  double now = m_clock();
  qint64 due = static_cast<qint64>( std::floor( ( now - m_startMsecs ) / m_periodMsecs ) ) + 1; // tick 0 at the start itself
  if( due - m_scheduled > c_maxCatchUpTicks )
  {
    // Held up far longer than a playout can make good: a new schedule from now, its first tick at once.
    ++m_resyncs;
    m_startMsecs = now;
    m_scheduled = 0;
    due = 1;
  }
  while( m_active && m_scheduled < due )
  {
    ++m_scheduled;
    ++m_ticks;
    if( m_handler )
      m_handler();
  }
  if( !m_active || !mp_timer )
    return;
  // The next tick's due time on the clock, not one period from now: a late tick shortens the wait for the next.
  now = m_clock();
  const double next_due = m_startMsecs + static_cast<double>( m_scheduled ) * m_periodMsecs;
  mp_timer->start( std::max( 0, static_cast<int>( std::ceil( next_due - now ) ) ) );
}
