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

namespace
{
  constexpr qint64 c_answerWindowWithoutPeriodMsecs = 60000; // the beep never repeats: a source is still answered at most once a minute
}

void SmartLegacyBeep::setConfig( int period_secs, int jitter_min_percent, int answer_sources_max )
{
  m_periodSecs = std::max( 0, period_secs );
  m_answerSourcesMax = std::max( 1, answer_sources_max );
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
  m_answered.clear();
}

void SmartLegacyBeep::forgetAnsweredHost( const QHostAddress& host, const QList<QHostAddress>& own_addresses )
{
  QList<QHostAddress> own;
  own.reserve( own_addresses.size() );
  for( const QHostAddress& address : own_addresses )
    own.append( NetworkAddress::normalizedHostAddress( address ) );
  const auto is_this_computer = [ &own ]( const QHostAddress& address ) { return address.isLoopback() || own.contains( address ); };

  const QHostAddress normalized = NetworkAddress::normalizedHostAddress( host );
  const bool here = is_this_computer( normalized );
  m_answered.removeIf( [ & ]( const QHash<QString, Answered>::iterator& it )
  {
    return here ? is_this_computer( it->host ) : it->host == normalized;
  } );
}

bool SmartLegacyBeep::mayAnswer( const NetworkAddress& address, qint64 now_msecs )
{
  const QString key = address.toString();
  if( m_nativeSources.contains( key ) )
    return false;
  const qint64 window_msecs = m_periodSecs > 0 ? static_cast<qint64>( m_periodSecs ) * 1000 : c_answerWindowWithoutPeriodMsecs;
  const auto answered = m_answered.constFind( key );
  if( answered != m_answered.constEnd() && now_msecs - answered->atMsecs < window_msecs )
    return false;
  if( answered == m_answered.constEnd() && m_answered.size() >= m_answerSourcesMax )
  {
    m_answered.removeIf( [ now_msecs, window_msecs ]( const QHash<QString, Answered>::iterator& it ) { return now_msecs - it->atMsecs >= window_msecs; } );
    if( m_answered.size() >= m_answerSourcesMax )
      return false;
  }
  m_answered.insert( key, Answered{ address.hostAddress(), now_msecs } );
  return true;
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
