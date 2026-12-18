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
#include "SmartJustFound.h"
#include "BootClock.h"

#include <QSettings>

#include <algorithm>

namespace
{
constexpr auto c_minutesKey = "Users/JustFoundMinutes";
} // anonymous namespace

SmartJustFound::SmartJustFound( int minutes, MonotonicClock clock )
 : m_keptMsecs( qint64{ std::clamp( minutes, 0, c_mostMinutes ) } * 60 * 1000 ),
   m_clock( clock ? std::move( clock ) : MonotonicClock( &BootClock::msecs ) )
{
}

int SmartJustFound::minutesFrom( const QSettings& settings, const std::optional<int>& rc_minutes )
{
  bool is_number = false;
  const int own = settings.value( QLatin1String( c_minutesKey ), c_defaultMinutes ).toInt( &is_number );
  return std::clamp( rc_minutes.value_or( is_number ? own : c_defaultMinutes ), 0, c_mostMinutes );
}

void SmartJustFound::note( quint32 serial, const QSet<VNumber>& found )
{
  if( serial != m_serial )
    m_foundAt.clear();
  m_serial = serial;
  m_found = found;
  const qint64 now = m_clock();
  for( VNumber user_id : found )
  {
    if( !m_foundAt.contains( user_id ) )
      m_foundAt.insert( user_id, now );
  }
}

QSet<VNumber> SmartJustFound::users() const
{
  QSet<VNumber> tagged;
  for( VNumber user_id : m_found )
  {
    if( msecsLeft( user_id ) > 0 )
      tagged.insert( user_id );
  }
  return tagged;
}

std::optional<int> SmartJustFound::msecsToNextChange() const
{
  std::optional<int> next;
  for( VNumber user_id : m_found )
  {
    const qint64 left = msecsLeft( user_id );
    if( left > 0 )
      next = std::min( next.value_or( static_cast<int>( left ) ), static_cast<int>( left ) ); // a day at most: it fits
  }
  return next;
}

qint64 SmartJustFound::msecsLeft( VNumber user_id ) const
{
  return m_foundAt.value( user_id ) + m_keptMsecs - m_clock();
}
