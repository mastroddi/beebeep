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


#include "ClockGuard.h"
#include "BootClock.h"
#include "Log.h"

#include <QSettings>
#include <QTimeZone>

#include <cstdlib>

namespace
{

constexpr auto c_toleranceHoursSettingsKey = "Cleanup/ClockToleranceHours";
constexpr auto c_lastClockSeenSettingsKey = "Cleanup/LastClockSeen";
constexpr auto c_clockConfirmedUpToSettingsKey = "Cleanup/ClockConfirmedUpTo";

/**
 * How far the wall clock's advance may differ from BootClock's
 * between two checkForJump() calls before it counts as somebody changing
 * the time. Both readings are taken at the same instant, so a late tick
 * delays them equally and cancels out; what is left is ordinary clock
 * drift, microseconds per second. One second is far above that and far
 * below any jump worth noticing.
 */
constexpr qint64 c_jumpSlackMs = 1000;

} // anonymous namespace

ClockGuard::ClockGuard() = default;

void ClockGuard::load( const QSettings& settings )
{
  if( settings.contains( QLatin1String( c_toleranceHoursSettingsKey ) ) )
    setToleranceHours( settings.value( QLatin1String( c_toleranceHoursSettingsKey ) ).toInt() );

  const qint64 last_seen_ms = settings.value( QLatin1String( c_lastClockSeenSettingsKey ), 0 ).toLongLong();
  if( last_seen_ms > 0 )
    raiseStoredFloor( QDateTime::fromMSecsSinceEpoch( last_seen_ms, QTimeZone::UTC ) );

  const qint64 confirmed_ms = settings.value( QLatin1String( c_clockConfirmedUpToSettingsKey ), 0 ).toLongLong();
  if( confirmed_ms > 0 )
    m_confirmedUpTo = QDateTime::fromMSecsSinceEpoch( confirmed_ms, QTimeZone::UTC );
}

void ClockGuard::save( QSettings& settings ) const
{
  // now(), never the system clock: under a clamp the clamped value is the
  // plausible one, and it is what everything else written this session was
  // stamped with. A clock that is *ahead* still leaves its own reading
  // here, which is exactly why the stored floor is not a certain one.
  settings.setValue( QLatin1String( c_lastClockSeenSettingsKey ), nowUtc().toMSecsSinceEpoch() );
  if( m_confirmedUpTo.isValid() )
    settings.setValue( QLatin1String( c_clockConfirmedUpToSettingsKey ), m_confirmedUpTo.toMSecsSinceEpoch() );
}

void ClockGuard::setBuildEpochSecs( qint64 build_epoch_secs )
{
  m_buildEpochSecs = build_epoch_secs > 0 ? build_epoch_secs : 0;
}

void ClockGuard::raiseStoredFloor( const QDateTime& dt )
{
  if( !dt.isValid() )
    return;

  if( !m_storedFloor.isValid() || dt > m_storedFloor )
    m_storedFloor = dt.toUTC();
}

void ClockGuard::raiseStoredFloorFromMessage( const QDateTime& stamp )
{
  if( m_confirmedUpTo.isValid() && stamp.isValid() && stamp <= m_confirmedUpTo )
    return;
  raiseStoredFloor( stamp );
}

void ClockGuard::setToleranceHours( int hours )
{
  m_toleranceMs = hours > 0 ? static_cast<qint64>( hours ) * 3600 * 1000 : 0;
}

void ClockGuard::start()
{
  evaluate();
}

QDateTime ClockGuard::buildFloor() const
{
  return m_buildEpochSecs > 0 ? QDateTime::fromSecsSinceEpoch( m_buildEpochSecs, QTimeZone::UTC ) : QDateTime();
}

QDateTime ClockGuard::storedFloor() const
{
  return m_storedFloor;
}

QDateTime ClockGuard::systemClockNow() const
{
  return systemNow();
}

QDateTime ClockGuard::violatedFloorValue() const
{
  return m_clampBase;
}

QDateTime ClockGuard::nowUtc() const
{
  if( !m_clampBase.isValid() )
    return systemNow();

  return m_clampBase.addMSecs( bootClockMSecs() - m_clampBaseBootMs );
}

QDateTime ClockGuard::now() const
{
  return nowUtc().toLocalTime();
}

bool ClockGuard::checkForJump()
{
  const qint64 boot_ms = bootClockMSecs();
  const qint64 wall_ms = systemNow().toMSecsSinceEpoch();
  const qint64 boot_advance = boot_ms - m_lastBootMs;
  const qint64 wall_advance = wall_ms - m_lastWallMs;

  m_lastBootMs = boot_ms;
  m_lastWallMs = wall_ms;

  if( std::llabs( wall_advance - boot_advance ) <= c_jumpSlackMs )
    return false;

  qCDebug( lcCore ) << "ClockGuard saw the system clock move" << wall_advance << "ms while" << boot_advance
                     << "ms really went by -- somebody changed the time; re-evaluating";
  evaluate();
  return true;
}

bool ClockGuard::acceptUserTime( const QDateTime& stated_now )
{
  if( !stated_now.isValid() )
    return false;

  const QDateTime build_floor = buildFloor();
  if( build_floor.isValid() && stated_now < build_floor )
  {
    qCWarning( lcCore ) << "ClockGuard refuses the time it was given," << qPrintable( stated_now.toString( Qt::ISODate ) )
                         << "-- it is below this build's own commit date," << qPrintable( build_floor.toString( Qt::ISODate ) );
    return false;
  }

  m_storedFloor = stated_now.toUTC();
  m_clampBase = m_storedFloor;
  m_clampBaseBootMs = bootClockMSecs();
  m_lastBootMs = m_clampBaseBootMs;
  m_lastWallMs = systemNow().toMSecsSinceEpoch();
  m_violatedFloor = Floor::None; // the question has been answered: nothing left to report
  m_shortfallMs = 0;

  qCDebug( lcCore ) << "ClockGuard took the time it was given:" << qPrintable( m_clampBase.toString( Qt::ISODate ) )
                     << "-- the system clock itself is left alone, and this correction is not persisted";
  return true;
}

bool ClockGuard::confirmSystemClock()
{
  const QDateTime dismissed_floor = m_storedFloor;
  if( !acceptUserTime( systemNow() ) )
    return false;

  if( dismissed_floor.isValid() && ( !m_confirmedUpTo.isValid() || dismissed_floor > m_confirmedUpTo ) )
    m_confirmedUpTo = dismissed_floor;
  qCDebug( lcCore ) << "ClockGuard was told the system clock is right: stamps up to"
                     << qPrintable( m_confirmedUpTo.toString( Qt::ISODate ) ) << "no longer raise the stored floor";
  return true;
}

QDateTime ClockGuard::confirmedUpTo() const
{
  return m_confirmedUpTo;
}

QString ClockGuard::floorToString( Floor floor )
{
  switch( floor )
  {
  case Floor::Build:  return QStringLiteral( "Build" );
  case Floor::Stored: return QStringLiteral( "Stored" );
  case Floor::None:
  case Floor::NumFloors:
    break;
  }
  return QStringLiteral( "None" );
}

void ClockGuard::evaluate()
{
  const QDateTime system_now = systemNow();
  const QDateTime build_floor = buildFloor();

  m_lastBootMs = bootClockMSecs();
  m_lastWallMs = system_now.toMSecsSinceEpoch();

  // The clamp stands on the **highest** broken floor, so every stamp lands
  // above everything already stored; what is *reported* is the build floor
  // whenever it is broken, because that one is certain (class comment).
  QDateTime clamp_base;
  Floor violated = Floor::None;

  if( build_floor.isValid() && system_now < build_floor )
  {
    clamp_base = build_floor;
    violated = Floor::Build;
  }

  if( m_storedFloor.isValid() && system_now < m_storedFloor )
  {
    if( !clamp_base.isValid() || m_storedFloor > clamp_base )
      clamp_base = m_storedFloor;
    // The build floor names the problem only when it is itself past the
    // tolerance: a clock a few hours behind a build of this morning and a
    // year behind what was stored is the stored floor's question, and
    // "before this BeeBEEP was made" would name the wrong date.
    const bool build_within_tolerance = violated == Floor::Build
                                        && build_floor.toMSecsSinceEpoch() - m_lastWallMs <= m_toleranceMs;
    if( violated == Floor::None || build_within_tolerance )
      violated = Floor::Stored;
  }

  const bool was_clamped = m_clampBase.isValid();
  m_violatedFloor = violated;
  m_clampBase = clamp_base;
  m_clampBaseBootMs = m_lastBootMs;
  m_shortfallMs = clamp_base.isValid() ? clamp_base.toMSecsSinceEpoch() - m_lastWallMs : 0;

  if( m_clampBase.isValid() )
  {
    qCWarning( lcCore ) << "ClockGuard is holding the clock at" << qPrintable( m_clampBase.toString( Qt::ISODate ) )
                         << "-- the system says" << qPrintable( system_now.toString( Qt::ISODate ) ) << ", below the"
                         << ( m_violatedFloor == Floor::Build ? "build date (certain)" : "last time this installation stored (not certain)" );
  }
  else if( was_clamped )
  {
    qCDebug( lcCore ) << "ClockGuard released the clock: the system clock is above every floor again --"
                       << qPrintable( system_now.toString( Qt::ISODate ) );
  }
}

QDateTime ClockGuard::systemNow() const
{
  return QDateTime::currentDateTimeUtc();
}

qint64 ClockGuard::bootClockMSecs() const
{
  return BootClock::msecs();
}
