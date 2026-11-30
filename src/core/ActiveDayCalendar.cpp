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


#include "ActiveDayCalendar.h"

#include <QSettings>

namespace
{

constexpr auto c_activeDaySettingsKey = "Cleanup/ActiveDay";
constexpr auto c_activeDayDateSettingsKey = "Cleanup/ActiveDayDate";

} // anonymous namespace

void ActiveDayCalendar::load( const QSettings& settings )
{
  const int saved_day = settings.value( QLatin1String( c_activeDaySettingsKey ), 1 ).toInt();
  m_today = saved_day >= 1 ? saved_day : 1; // hand-edited or corrupted: never a day that reads as "never stamped"
  m_lastCountedDate = QDate::fromString( settings.value( QLatin1String( c_activeDayDateSettingsKey ) ).toString(), Qt::ISODate );
}

void ActiveDayCalendar::save( QSettings& settings ) const
{
  settings.setValue( QLatin1String( c_activeDaySettingsKey ), m_today );
  settings.setValue( QLatin1String( c_activeDayDateSettingsKey ), m_lastCountedDate.toString( Qt::ISODate ) );
}

bool ActiveDayCalendar::noteToday( const QDate& local_date )
{
  if( !local_date.isValid() || local_date == m_lastCountedDate )
    return false;

  // The very first date ever seen opens day 1 rather than closing it.
  if( m_lastCountedDate.isValid() )
    ++m_today;

  m_lastCountedDate = local_date;
  return true;
}

int ActiveDayCalendar::activeDaysSince( int active_day ) const noexcept
{
  if( active_day < 1 || active_day >= m_today )
    return 0;

  return m_today - active_day;
}
