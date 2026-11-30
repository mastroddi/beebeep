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

#ifndef MM_BIRTHDATERULES_H
#define MM_BIRTHDATERULES_H

#include <QDate>
#include <QString>

/**
 * @namespace BirthDateRules
 * @brief Which birth date the local user may save, and the one text form it crosses QML, the console and the settings in.
 *
 * One place for the rule, as TextRules is for names: AppController (the
 * profile screen), ConsoleServer (`set_profile`) and Core's import of an
 * old installation all ask it, so none of them can accept what another
 * refuses.
 *
 * **Deliberately no clock inside**: the caller passes today's date,
 * which is Core's trusted clock (ClockGuard) and never
 * QDate::currentDate() -- a system clock set back a year must not make
 * a real birth date read "in the future". The floors ClockGuard stands
 * on only make the rule more lenient, never stricter.
 *
 * **Deliberately not in Core::updateLocalProfile()**, which stays a
 * whole-object setter: the rule lives with the callers that turn input
 * into a profile, the TextRules pattern. **Peer data is never refused**: a
 * peer's birth date is shown as it arrives.
 */
namespace BirthDateRules
{

/** @brief The earliest year a birth date may have. */
constexpr int c_earliestYear = 1900;

/**
 * @enum BirthDateProblem
 * @brief Why birthDateProblem() refused a date -- compared by callers, never serialized.
 */
enum class BirthDateProblem
{
  None = 0,
  InFuture = 1,        /**< Later than the caller's today. */
  Before1900 = 2,      /**< Earlier than 1 January of c_earliestYear. */
  NumBirthDateProblems
};

/**
 * @brief Checks a birth date the local user entered, before it is saved.
 * @param date The date; an invalid (null) date means "not set" and is always fine.
 * @param today Today by Core's trusted clock (Core::clockGuard().now().date()).
 * @return BirthDateProblem::None if date may be saved.
 */
[[nodiscard]] BirthDateProblem birthDateProblem( const QDate& date, const QDate& today ) noexcept;

/**
 * @brief Reads the ISO text form ("yyyy-MM-dd", or "" for not set) every caller hands a birth date in.
 *
 * **Deliberately text, never a JS Date**: a JavaScript Date carries a time
 * and a time zone, and a midnight shifted by one hour is the previous day.
 * Strict: exactly ten characters, a real day of a real month -- "1999-02-31"
 * or "31-12-1999" do not read.
 * @param text The text; surrounding spaces are not trimmed.
 * @param ok Set to false when text is neither empty nor such a date.
 * @return The date; invalid when text is empty or does not read.
 */
[[nodiscard]] QDate fromIsoText( const QString& text, bool* ok = nullptr );

/** @brief date's ISO text form, "" for an invalid (not set) date -- fromIsoText()'s inverse. */
[[nodiscard]] QString toIsoText( const QDate& date );

} // namespace BirthDateRules

#endif // MM_BIRTHDATERULES_H
