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

#ifndef MM_DURATIONTEXT_H
#define MM_DURATIONTEXT_H

#include <QString>

/**
 * @brief How BeeBEEP writes a length: compact() once it is over, clock() while it runs.
 *
 * Every length on screen goes through here; QML reaches compact() as
 * `appController.compactDuration()`. **Deliberately two forms**: a length
 * that is over reads at a glance as "4m,32s" (a voice note's, an ended
 * call's), where "00:04" reads as a time of day; a clock that ticks under
 * the eyes (a call in progress) stays "4:12".
 */
namespace DurationText
{

/**
 * @brief msecs as a short length: "0s", "4s", "4m,32s", "2m", "1h,3m", "1h".
 *
 * Each unit is translated, its letter differing per language; a smaller
 * part that is zero is left out ("2m", not "2m,0s").
 * @param msecs The length in milliseconds, cut to whole seconds; negative reads "0s".
 */
[[nodiscard]] QString compact( qint64 msecs );

/** @brief msecs as a running clock: "0:07", "4:12", "1:02:05" -- digits, the same in every language; negative reads "0:00". */
[[nodiscard]] QString clock( qint64 msecs );

} // namespace DurationText

#endif // MM_DURATIONTEXT_H
