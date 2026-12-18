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


#ifndef MM_ACTIVEDAYCALENDAR_H
#define MM_ACTIVEDAYCALENDAR_H

#include <QDate>

class QSettings;

/**
 * @class ActiveDayCalendar
 * @brief Counts the days on which this installation ran -- a calendar no system clock can move.
 *
 * **Why "has this peer been away long enough" is not asked of the wall
 * clock**. Were Core::removeInactiveUsers() to compare
 * User::lastConnection() with today's date, a system clock set to 2099
 * would make every offline contact seventy years inactive; a session
 * under a clock stuck in 2019 would stamp everybody "last seen in 2019",
 * to be swept once the clock was right again; and a PC simply switched
 * off for two months would find all its contacts sixty days inactive an
 * hour after it came back. The removal is not private: it first takes the
 * user out of every group this installation administers, and that travels
 * to the other members.
 *
 * **The rule**: today() is a plain number. It goes up by one when the
 * local date differs from the last date counted -- *differs*, forward or
 * backward, so a clock that jumps by seventy years, in either direction,
 * costs exactly one day. A peer is stamped with today() whenever it is
 * seen, and "inactive for N days" means N of *our own* active days went
 * by without seeing it: a machine that was off counted nothing.
 *
 * **0 is never a day**: today() starts at 1, so 0 is free to mean "never
 * stamped" in whatever stores a day (User::lastSeenActiveDay()).
 *
 * No Core, no clock of its own: the date is always an argument.
 */
class ActiveDayCalendar
{
public:
  ActiveDayCalendar() noexcept = default;

  /** @brief Restores the calendar from settings ("Cleanup/ActiveDay", "Cleanup/ActiveDayDate"); anything missing or unusable leaves it at day 1 with no date counted yet. */
  void load( const QSettings& settings );

  /** @brief Persists the calendar -- worth calling only when noteToday() returned true. */
  void save( QSettings& settings ) const;

  /**
   * @brief Tells the calendar what the local date is right now.
   * @return true if that counted as a new active day (the caller then saves).
   */
  [[nodiscard]] bool noteToday( const QDate& local_date );

  /** @brief The current active day, 1 or more. */
  [[nodiscard]] inline int today() const noexcept;

  /** @brief The last local date counted as an active day; invalid before the first. */
  [[nodiscard]] inline const QDate& lastCountedDate() const noexcept;

  /** @brief How many active days went by since active_day; 0 if active_day is today, not a day at all (0 or less), or somehow ahead of today. */
  [[nodiscard]] int activeDaysSince( int active_day ) const noexcept;

private:
  int m_today{ 1 };
  QDate m_lastCountedDate;
};

inline int ActiveDayCalendar::today() const noexcept { return m_today; }
inline const QDate& ActiveDayCalendar::lastCountedDate() const noexcept { return m_lastCountedDate; }

#endif // MM_ACTIVEDAYCALENDAR_H
