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


#ifndef MM_STRANGERCHATCONFIG_H
#define MM_STRANGERCHATCONFIG_H

/**
 * @struct StrangerChatConfig
 * @brief The pace of what someone who is not a contact sends in a private chat: how many a minute, and how many back to back.
 *
 * The same four paths as DefaultChatConfig: StrangerChatConfigStore names
 * them, `beebeep.rc`'s `[Scaling]` section, `--param=<name>=<value>` and
 * the console's `set_parameter` set them, and `network_stats` reports
 * them. Core holds them and hands them to SmartStrangerChatPace, whose two
 * buckets per sender -- what is acknowledged, what is best-effort -- both
 * follow them.
 *
 * **Far above any person**: thirty a minute with sixty back to back lets
 * a quick exchange through untouched and holds only a flood.
 *
 * **Deliberately bare camelCase fields**: a plain data holder.
 */
struct StrangerChatConfig
{
  int pacePerMinute{ 30 }; /**< How many of each kind come back to a sender's bucket every minute. */
  int paceBurst{ 60 };     /**< How many of each kind a sender may send back to back: a bucket's size. */
};

#endif // MM_STRANGERCHATCONFIG_H
