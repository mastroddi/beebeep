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

#ifndef MM_SMARTUPDATENOTICE_H
#define MM_SMARTUPDATENOTICE_H

#include <QDate>
#include <QString>

/**
 * @class SmartUpdateNotice
 * @brief Decides whether a newer BeeBEEP is worth telling the person about, and whether the bar on top shows it.
 *
 * **Decides, never fetches and never shows**: UpdateChecker reads the
 * signed file, Core keeps what this decides, the window shows it. Pure,
 * so every case is a test row.
 *
 * **Versions are compared as numbers**, `x.y.z` part by part (5.99.1 is
 * older than 6.0.0, 6.0.10 newer than 6.0.9); an offered version that is
 * not one is never newer, and one is newer than an own that is not one.
 *
 * **The serial, never a date**: the file's `serial` only grows, so a
 * lower one than the highest accepted is an older file replayed and is
 * refused; an equal one is the same file read again. A wrong clock
 * decides nothing.
 *
 * **At most one automatic check a calendar day**, so that the requests the
 * site counts are the installations used that day, with no id sent. The one
 * place a date is read, so it is compared for equality only and a clock that
 * cannot be believed gives no date at all: at worst one check too many,
 * never a machine that stops checking.
 */
class SmartUpdateNotice
{
public:
  /**
   * @brief True when \p offered is a version and a higher one than \p own.
   * @param offered The version the signed file names for this platform.
   * @param own This build's version, or the version dismissed.
   */
  [[nodiscard]] static bool isNewer( const QString& offered, const QString& own );

  /**
   * @brief True when a file of \p serial may be read, the highest accepted so far being \p highest_accepted.
   * @param serial The file's serial.
   * @param highest_accepted The highest serial accepted before, 0 before any.
   */
  [[nodiscard]] static bool acceptsSerial( qint64 serial, qint64 highest_accepted ) noexcept;

  /**
   * @brief True when an automatic check may run: not yet today, or today is not known.
   *
   * **Deliberately "different", not "later"**: a clock moved back must not
   * hold the checks back until it catches up with the stored date.
   * @param last_check The local date of the last check a server answered, invalid before any.
   * @param today Today's local date, invalid when the clock cannot be believed.
   */
  [[nodiscard]] static bool checksToday( const QDate& last_check, const QDate& today ) noexcept;

  /**
   * @brief True when the bar on top shows \p newer: a newer version is known and it is not the very one the person dismissed.
   *
   * **Deliberately "Not now" dismisses that version only**: any other
   * brings the bar back, as WhatsApp Desktop's does -- a later one, and an
   * earlier one too: a version dismissed from a file signed by mistake
   * or by a stolen key (9999.0) would otherwise hide every honest one
   * below it for good.
   * @param newer The newer version known, empty when none.
   * @param dismissed The version the person dismissed last, empty when none.
   */
  [[nodiscard]] static bool showsBanner( const QString& newer, const QString& dismissed );
};

#endif // MM_SMARTUPDATENOTICE_H
