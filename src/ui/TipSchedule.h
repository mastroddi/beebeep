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

#ifndef MM_TIPSCHEDULE_H
#define MM_TIPSCHEDULE_H

#include <QDate>
#include <QString>
#include <QStringList>

/**
 * @class TipSchedule
 * @brief Decides which tip the card shows: at the start, at most once a day, the next one not seen; or one asked for now.
 *
 * The tips come in their order, already those of this platform; a tip is
 * seen once the person pressed "Got it" on it. **At the start**: nothing
 * while tips are off, nothing twice on one day (the day a tip was last
 * shown is kept), else the first tip not seen -- nothing once every one is.
 * **Asked for** (the desktop's "Tip of the day"): the first tip not seen,
 * tips on or off, any day; once every one is seen, the first again, and the
 * caller is told so it can say it.
 *
 * **Deliberately "another day", not "a later day"**: the day is the
 * system's, which may be wrong (it may even go back). A later-day rule
 * would show no tip for as long as a clock put ahead once stays behind
 * that day; "another day" shows one tip more at worst, which harms nobody.
 *
 * **Deliberately pure**: the caller passes the stored state and today;
 * TipController keeps the state.
 */
class TipSchedule
{
public:
  /**
   * @brief The tip to show at the start, or an empty string for none.
   * @param tip_ids This platform's tips, in their order.
   * @param seen_ids The tips the person has marked seen.
   * @param enabled False once the person chose "No more tips".
   * @param last_shown_day The day a tip was last shown at the start; null if never.
   * @param today The system's day.
   */
  [[nodiscard]] static QString atStart( const QStringList& tip_ids, const QStringList& seen_ids, bool enabled, const QDate& last_shown_day, const QDate& today );

  /**
   * @brief The tip to show when asked for: the first not seen, else the first of all.
   * @param tip_ids This platform's tips, in their order.
   * @param seen_ids The tips the person has marked seen.
   * @param p_all_seen Set to true when every tip is seen and the first is given again; may be null.
   * @return Empty only when there is no tip at all.
   */
  [[nodiscard]] static QString onDemand( const QStringList& tip_ids, const QStringList& seen_ids, bool* p_all_seen = nullptr );
};

#endif // MM_TIPSCHEDULE_H
