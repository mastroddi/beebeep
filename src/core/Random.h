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

#ifndef MM_RANDOM_H
#define MM_RANDOM_H

#include <QRandomGenerator64>

/**
 * @namespace Random
 * @brief The one place non-cryptographic pseudo-random numbers are generated, so every caller shares the same engine instead of each reaching for QRandomGenerator on its own.
 *
 * **Deliberately not for anything security-sensitive.** SecurityManager
 * already uses QRandomGenerator::system() (the OS CSPRNG) for nonces and
 * key material, which needs a stronger guarantee than the fast, global
 * QRandomGenerator64 engine used here -- that call stays exactly where it
 * is and must never be routed through this namespace. Random is for
 * everything else that just needs an unpredictable value: e.g.
 * ColorPalette::pickUnused() choosing among equally-valid colors.
 */
namespace Random
{

/**
 * @brief Returns a pseudo-random 32-bit signed integer in [from, to], inclusive.
 * @return to itself if from >= to, rather than treating that as an error.
 */
[[nodiscard]] inline qint32 number32( qint32 from, qint32 to ) noexcept
{
  if( from >= to )
    return to;

  return QRandomGenerator64::global()->bounded( from, to + 1 );
}

/**
 * @brief Returns a pseudo-random 64-bit signed integer in [from, to], inclusive.
 * @return to itself if from >= to, rather than treating that as an error.
 */
[[nodiscard]] inline qint64 number64( qint64 from, qint64 to ) noexcept
{
  if( from >= to )
    return to;

  return QRandomGenerator64::global()->bounded( from, to + 1 );
}

} // namespace Random

#endif // MM_RANDOM_H
