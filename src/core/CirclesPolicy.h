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


#ifndef MM_CIRCLESPOLICY_H
#define MM_CIRCLESPOLICY_H

#include "CircleList.h"

#include <optional>

/**
 * @struct CirclesPolicy
 * @brief The administrator's circles: the list, locked only when the rc sets it.
 *
 * Read from the rc file (RcPolicy::circlesPolicy(): `[Circles] Names` and
 * `[Circles] OnEveryNetwork`, each locked on its own).
 * A list present here is the local one, shown and not editable, and the
 * user's own is not read; absent, the list stays the user's. This is how
 * an office is set up with nothing for its users to do. A plain data
 * holder: bare fields.
 */
struct CirclesPolicy
{
  std::optional<CircleList> circles; /**< Set: the circles, locked. */
  std::optional<bool> onEveryNetwork; /**< Set: whether circles count on every network, locked; unset, the user's own choice. */

  /** @brief No circles, locked: what has no circles at all, the headless relay. */
  [[nodiscard]] static CirclesPolicy none() { return CirclesPolicy{ CircleList() }; }

  [[nodiscard]] bool operator==( const CirclesPolicy& other ) const = default;
};

#endif // MM_CIRCLESPOLICY_H
