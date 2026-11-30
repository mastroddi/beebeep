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



#ifndef MM_WAKECONFIG_H
#define MM_WAKECONFIG_H

#include <QMetaType>

/**
 * @struct WakeConfig
 * @brief The tunable numbers of a phone's periodic wake in the background: how often, how long a link may stay silent, how long the CPU is held.
 *
 * The same four paths as the other parameter families: WakeConfigStore
 * names them, the `[Scaling]` section, `--param=<name>=<value>` and the
 * console's `set_parameter` set them, and `network_stats` reports them.
 * Core holds them and runs the wake (Core::onBackgroundWake()); Android's
 * alarm reads the interval and the hold when it is armed.
 *
 * **Deliberately bare camelCase fields named as the parameters**: a plain
 * data holder with no invariant of its own.
 */
struct WakeConfig
{
  int backgroundWakeIntervalMsecs{ 600000 }; /**< A wake this often while the background service runs (Doze lets one through about every 9 minutes); 0: no wake. */
  int backgroundWakeProbeMsecs{ 4000 };      /**< At a wake, an open link that has not answered its Ping after this long is closed as dead -- then dialed again in the same wake. */
  int backgroundWakeHoldMsecs{ 12000 };      /**< The longest a wake holds the CPU, released sooner once its work settles: the probe, the saved addresses' wait, a connect, a margin. */
};

Q_DECLARE_METATYPE( WakeConfig )

#endif // MM_WAKECONFIG_H
