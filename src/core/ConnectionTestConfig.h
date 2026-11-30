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


#ifndef MM_CONNECTIONTESTCONFIG_H
#define MM_CONNECTIONTESTCONFIG_H

/**
 * @struct ConnectionTestConfig
 * @brief The tunable numbers of the connection test -- how long the requester waits, and how much the answerer gives.
 *
 * The same four paths as DefaultChatConfig: ConnectionTestConfigStore
 * names them, `beebeep6.ini`'s `[ConnectionTest]` section, `--param=<name>=<value>`
 * and the console's `set_parameter` set them, and `network_stats` reports
 * them.
 *
 * **The way back below the reply's wait**: the answerer dials back before
 * it replies, so a way back allowed as long as the requester waits would
 * leave the reply arriving after the requester gave up. Nothing enforces
 * it -- a number set by hand for a test may break it on purpose.
 * **Deliberately bare camelCase fields**: a plain holder.
 */
struct ConnectionTestConfig
{
  int connectionTestDeadlineMsecs{ 30000 };   /**< The whole test, from its start: past it, whatever is not known yet is final (no answer, no reply). */
  int connectionTestReplyMsecs{ 12000 };      /**< How long the requester waits for the reply once its request left. */
  int connectionTestWayBackMsecs{ 5000 };     /**< How long the answerer's dial back may stay silent before it counts as no answer. */
  int connectionTestWayBackBurst{ 3 };        /**< Dials back the answerer gives one requester at once. */
  int connectionTestWayBackPerTick{ 1 };      /**< Dials back given back to every requester per tick of Core's (a second). */
};

#endif // MM_CONNECTIONTESTCONFIG_H
