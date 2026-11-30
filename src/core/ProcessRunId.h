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


#ifndef MM_PROCESSRUNID_H
#define MM_PROCESSRUNID_H

#include <QByteArray>

/**
 * @brief This process's run id: 16 random bytes minted at its first use, the same for the whole run, stored nowhere.
 *
 * Carried in every Hello after the static key, so that an installation
 * meeting its own uuid and key can tell itself (the same run id: a
 * loopback, a NAT's reflection) from a copy of itself running elsewhere
 * (another run id: a restored backup, a copied folder, a cloned machine).
 * **Deliberately per process and never saved**: a copied folder copies
 * whatever is saved, and only a value that no copy can carry tells the two
 * copies apart. A restart is a new run id of the same single copy, which
 * meets nobody with the old one.
 */
namespace ProcessRunId
{

/** @brief Bytes in a run id. */
constexpr int c_size = 16;

/** @brief This process's run id, minted from the system's random source at the first call. */
[[nodiscard]] const QByteArray& value();

} // namespace ProcessRunId

#endif // MM_PROCESSRUNID_H
