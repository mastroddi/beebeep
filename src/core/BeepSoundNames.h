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

#ifndef MM_BEEPSOUNDNAMES_H
#define MM_BEEPSOUNDNAMES_H

#include <QLatin1StringView>
#include <QString>

/**
 * @brief The values of `[Notifications] BeepSound`: which sound a new message plays.
 *
 * Words, not numbers, in the settings file, the rc and the console alike;
 * an unknown word reads as the default (a later version's choice).
 */
namespace BeepSoundNames
{
/** BeeBEEP's beep, the louder one: the default. */
inline constexpr QLatin1StringView c_beeBeep{ "beebeep" };
/** BeeBEEP 5.x's quieter beep. */
inline constexpr QLatin1StringView c_beeBeep5{ "beebeep5" };
/** The person's own WAV, copied into the data folder. */
inline constexpr QLatin1StringView c_own{ "own" };
/** The notification's own sound, from the system; BeeBEEP's stays silent. */
inline constexpr QLatin1StringView c_system{ "system" };

/** @brief Whether value is one of the four. */
[[nodiscard]] inline bool isKnown( const QString& value )
{
  return value == c_beeBeep || value == c_beeBeep5 || value == c_own || value == c_system;
}
} // namespace BeepSoundNames

#endif // MM_BEEPSOUNDNAMES_H
