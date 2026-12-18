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

#include "MessageRetentionClock.h"

#include <QSettings>

namespace
{
constexpr auto c_lastDateSettingsKey = "Cleanup/MessagesLastDate";
constexpr auto c_datesStillNeededSettingsKey = "Cleanup/MessagesDatesNeeded";
constexpr auto c_hasJumpedSettingsKey = "Cleanup/MessagesDateJumped";
}

void MessageRetentionClock::load( const QSettings& settings, const QDate& last_counted_date )
{
  *this = MessageRetentionClock();
  if( !settings.contains( QLatin1String( c_lastDateSettingsKey ) ) && last_counted_date.isValid() )
  {
    m_lastDate = last_counted_date;
    m_datesStillNeeded = 0;
    return;
  }

  const QDate last_date = QDate::fromString( settings.value( QLatin1String( c_lastDateSettingsKey ) ).toString(), Qt::ISODate );
  bool ok = false;
  const int dates_still_needed = settings.value( QLatin1String( c_datesStillNeededSettingsKey ) ).toInt( &ok );
  if( !last_date.isValid() || !ok || dates_still_needed < 0 || dates_still_needed >= c_daysAfterAJump )
    return; // as a first start: today's date is written, nothing is old yet

  m_lastDate = last_date;
  m_datesStillNeeded = dates_still_needed;
  m_hasJumped = settings.value( QLatin1String( c_hasJumpedSettingsKey ) ).toBool();
}

void MessageRetentionClock::save( QSettings& settings ) const
{
  settings.setValue( QLatin1String( c_lastDateSettingsKey ), m_lastDate.toString( Qt::ISODate ) );
  settings.setValue( QLatin1String( c_datesStillNeededSettingsKey ), m_datesStillNeeded );
  settings.setValue( QLatin1String( c_hasJumpedSettingsKey ), m_hasJumped );
}

bool MessageRetentionClock::noteToday( const QDate& local_date )
{
  if( !local_date.isValid() || local_date == m_lastDate )
    return false;

  const bool is_first = !m_lastDate.isValid();
  const qint64 days_ahead = is_first ? 0 : m_lastDate.daysTo( local_date );
  m_lastDate = local_date;
  if( is_first )
    return true;

  const bool jumps_now = !m_hasJumped && days_ahead > c_maxDaysAhead;
  const bool goes_back_in_a_wait = m_hasJumped && days_ahead < 0;
  if( jumps_now || goes_back_in_a_wait )
  {
    m_hasJumped = true;
    m_datesStillNeeded = c_daysAfterAJump - 1; // this date is the first of them
    return true;
  }

  if( days_ahead > 0 && m_datesStillNeeded > 0 )
    --m_datesStillNeeded;
  if( m_datesStillNeeded == 0 )
    m_hasJumped = false;
  return true;
}

bool MessageRetentionClock::isTrusted() const noexcept
{
  return m_lastDate.isValid() && m_datesStillNeeded == 0;
}

int MessageRetentionClock::datesStillNeeded() const noexcept
{
  return m_datesStillNeeded;
}
