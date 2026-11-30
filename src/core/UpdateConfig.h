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

#ifndef MM_UPDATECONFIG_H
#define MM_UPDATECONFIG_H

#include <QMetaType>

/**
 * @struct UpdateConfig
 * @brief The tunable numbers of the check for a newer BeeBEEP: when the first check runs, how often the next ones.
 *
 * The same four paths as the other parameter families: UpdateConfigStore
 * names them, the `[Scaling]` section, `--param=<name>=<value>` and the
 * console's `set_parameter` set them, and `network_stats` reports them.
 * UpdateChecker reads them at its next arming. Whether it checks at all,
 * and where, is the administrator's `[Updates]` in beebeep.rc (UpdatePolicy).
 *
 * **Deliberately bare camelCase fields named as the parameters**: a plain
 * data holder with no invariant of its own.
 */
struct UpdateConfig
{
  int updateCheckStartDelaySecs{ 120 }; /**< The first check this long after the start, plus a random part of up to a minute: never competing with the start. */
  int updateCheckPeriodHours{ 24 };     /**< The next ones this often, plus a random part of up to an hour, on the monotonic clock. */
};

Q_DECLARE_METATYPE( UpdateConfig )

#endif // MM_UPDATECONFIG_H
