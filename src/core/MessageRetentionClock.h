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

#ifndef MM_MESSAGERETENTIONCLOCK_H
#define MM_MESSAGERETENTIONCLOCK_H

#include <QDate>

class QSettings;

/**
 * @class MessageRetentionClock
 * @brief Says whether today's date may make messages old: never on the day it has just jumped.
 *
 * A message's age is read off the calendar, and a clock set a year ahead
 * would make every message old: what it deleted would be gone for good.
 * ClockGuard knows a clock that is behind, and has no ceiling by design.
 * This is the ceiling for the one thing that cannot be undone.
 *
 * **The rule**: the date of each day BeeBEEP runs is written down. One
 * found more than c_maxDaysAhead after the last waits until BeeBEEP has
 * run on c_daysAfterAJump different dates, the first of them included,
 * each later than the one before, however far apart: a computer used every
 * ten days is heard at its third start. A date that goes back begins the
 * wait again. With no date written yet, the last day of use counted is
 * the last date; with none either, today's is, and tomorrow counts.
 *
 * **A clock left wrong for three days is believed**: nobody but the person
 * can tell it from a computer switched on after a year.
 *
 * No clock of its own: the date is always an argument.
 */
class MessageRetentionClock
{
public:
  /** A gap up to this many days between two dates is ordinary: a week's absence. */
  static constexpr int c_maxDaysAhead = 7;
  /** On how many dates going forward BeeBEEP runs before a jump is believed, the day of the jump included. */
  static constexpr int c_daysAfterAJump = 3;

  /**
   * @brief Restores what was written; anything unusable is as a first start.
   * @param settings Where it was written.
   * @param last_counted_date The last day of use this installation counted (ActiveDayCalendar::lastCountedDate()): with nothing written yet, an installation older than this class starts from it, trusted, and a jump is seen from there.
   */
  void load( const QSettings& settings, const QDate& last_counted_date = QDate() );

  /** @brief Writes it down -- worth calling only when noteToday() returned true. */
  void save( QSettings& settings ) const;

  /**
   * @brief Tells what the local date is.
   * @return True if something changed (the caller then saves).
   */
  [[nodiscard]] bool noteToday( const QDate& local_date );

  /** @brief True when the last date noted may make messages old. */
  [[nodiscard]] bool isTrusted() const noexcept;

  /** @brief How many more dates must follow before isTrusted(); 0 when it already is. */
  [[nodiscard]] int datesStillNeeded() const noexcept;

private:
  QDate m_lastDate;
  int m_datesStillNeeded{ 1 };
  bool m_hasJumped{ false };
};

#endif // MM_MESSAGERETENTIONCLOCK_H
