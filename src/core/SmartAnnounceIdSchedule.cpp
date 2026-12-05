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



#include "SmartAnnounceIdSchedule.h"

#include <algorithm>

QString SmartAnnounceIdSchedule::unicastScope()
{
  return QStringLiteral( "unicast" );
}

SmartAnnounceIdSchedule::SmartAnnounceIdSchedule( MonotonicClock clock, RandomBelow random, IdFactory factory )
 : m_clock( std::move( clock ) ),
   m_random( std::move( random ) ),
   m_factory( std::move( factory ) )
{
}

void SmartAnnounceIdSchedule::setPeriod( int period_secs, int jitter_min_percent ) noexcept
{
  m_periodSecs = std::max( 1, period_secs );
  m_jitterMinPercent = std::clamp( jitter_min_percent, 1, 100 );
}

bool SmartAnnounceIdSchedule::setScopes( const QStringList& scopes )
{
  QStringList wanted = scopes;
  wanted.sort();
  wanted.removeDuplicates();
  if( wanted == this->scopes() )
    return false;
  m_scopes.clear();
  const qint64 now_msecs = m_clock();
  for( const QString& scope : std::as_const( wanted ) )
    m_scopes.emplace( scope, freshScope( now_msecs ) );
  return true;
}

void SmartAnnounceIdSchedule::renewAll()
{
  const qint64 now_msecs = m_clock();
  for( auto& [ scope, ids ] : m_scopes )
    ids = freshScope( now_msecs );
}

bool SmartAnnounceIdSchedule::rotateDue()
{
  const qint64 now_msecs = m_clock();
  bool rotated = false;
  for( auto& [ scope, ids ] : m_scopes )
  {
    if( now_msecs < ids.rotatesAtMsecs )
      continue;
    ids.current = std::move( ids.next );
    ids.next = m_factory();
    ids.rotatesAtMsecs = now_msecs + drawPeriodMsecs();
    rotated = true;
  }
  return rotated;
}

QStringList SmartAnnounceIdSchedule::scopes() const
{
  QStringList keys;
  for( const auto& [ scope, ids ] : m_scopes )
    keys.append( scope );
  return keys; // std::map: already sorted
}

AnnounceId* SmartAnnounceIdSchedule::current( const QString& scope )
{
  const auto it = m_scopes.find( scope );
  return it == m_scopes.end() ? nullptr : &it->second.current;
}

const AnnounceId* SmartAnnounceIdSchedule::current( const QString& scope ) const
{
  const auto it = m_scopes.find( scope );
  return it == m_scopes.end() ? nullptr : &it->second.current;
}

const AnnounceId* SmartAnnounceIdSchedule::next( const QString& scope ) const
{
  const auto it = m_scopes.find( scope );
  return it == m_scopes.end() ? nullptr : &it->second.next;
}

qint64 SmartAnnounceIdSchedule::msecsUntilRotation( const QString& scope ) const
{
  const auto it = m_scopes.find( scope );
  if( it == m_scopes.end() )
    return -1;
  return std::max<qint64>( 0, it->second.rotatesAtMsecs - m_clock() );
}

qint64 SmartAnnounceIdSchedule::msecsUntilNextRotation() const
{
  qint64 earliest = -1;
  for( const auto& [ scope, ids ] : m_scopes )
  {
    if( earliest < 0 || ids.rotatesAtMsecs < earliest )
      earliest = ids.rotatesAtMsecs;
  }
  return earliest < 0 ? -1 : std::max<qint64>( 0, earliest - m_clock() );
}

SmartAnnounceIdSchedule::Scope SmartAnnounceIdSchedule::freshScope( qint64 now_msecs )
{
  Scope ids;
  ids.current = m_factory();
  ids.next = m_factory();
  ids.rotatesAtMsecs = now_msecs + drawPeriodMsecs();
  return ids;
}

qint64 SmartAnnounceIdSchedule::drawPeriodMsecs()
{
  const qint64 period_msecs = static_cast<qint64>( m_periodSecs ) * 1000;
  const qint64 shortest = period_msecs * m_jitterMinPercent / 100;
  const quint32 spread = static_cast<quint32>( std::min<qint64>( period_msecs - shortest + 1, 0xFFFFFFFF ) );
  return shortest + static_cast<qint64>( m_random( spread ) );
}
