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

#ifndef MM_DIAGNOSTICSCONFIG_H
#define MM_DIAGNOSTICSCONFIG_H

#include <QMetaType>

/**
 * @struct DiagnosticsConfig
 * @brief The tunable numbers of BeeBEEP's own health checks and of the boundary between Core and the interface: how often the main thread is probed, how late an answer is a stall, how long a busy Core may keep the interface waiting.
 *
 * The same four paths as the other parameter families:
 * DiagnosticsConfigStore names them, the `[Diagnostics]` section,
 * `--param=<name>=<value>` and the console's `set_parameter` set them,
 * and `network_stats` reports them. Core holds them; GuiStallWatchdog
 * and CorePublisher read them (Core::diagnosticsConfigChanged()).
 *
 * **Deliberately bare camelCase fields named as the parameters**: a plain
 * data holder with no invariant of its own.
 */
struct DiagnosticsConfig
{
  int guiStallProbeMsecs{ 500 };  /**< The main thread is sent a probe this often while the last one has been answered. */
  int guiStallWarnMsecs{ 1000 };  /**< A probe unanswered for longer than this is a stall: logged at its start and at its end, counted by network_stats. */
  int uiPublishMaxDelayMsecs{ 50 }; /**< A turn's state and signals reach the interface when Core's thread has nothing left to do, or after this long while it stays busy. */
  int suspendByeBudgetMsecs{ 300 }; /**< The system's sleep is held at most this long for the first Bye to leave; 0 holds nothing. */
  int sessionEndBudgetMsecs{ 2000 }; /**< The OS session ending: the longest the answer to the system waits for Core's stop (database closed). */
  int corePauseBudgetMsecs{ 500 }; /**< A phone going to the background: the longest the interface waits for Core to pause before the system may freeze the process. */
  int coreStartupBudgetMsecs{ 15000 }; /**< The start: the longest the main thread waits for Core's thread to build the services (a slow keyring, the database key's derivation). */
  int coreShutdownBudgetMsecs{ 10000 }; /**< The end: the longest the main thread waits for Core's thread to stop the services and end. */
  int uiSilenceMsecs{ 1000 }; /**< A post the interface has not taken for this long means it is not taking them: Core holds its turns and sends one picture at its return. */
};

Q_DECLARE_METATYPE( DiagnosticsConfig )

#endif // MM_DIAGNOSTICSCONFIG_H
