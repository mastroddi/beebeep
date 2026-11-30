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

#ifndef MM_MESSAGECHANGECONFIG_H
#define MM_MESSAGECHANGECONFIG_H

/**
 * @struct MessageChangeConfig
 * @brief How long after writing it the sender may still edit an own message, or delete it for everyone.
 *
 * The same four paths as GroupsConfig: MessageChangeConfigStore names
 * them, `beebeep.rc`'s `[Messages]` section, `--param=<name>=<value>`
 * and the console's `set_parameter` set them, and `network_stats`
 * reports them. **0 turns the change off**: an office that keeps its
 * chats as a record sets both to 0. Counted from the message's creation
 * on the sender's own clock, never extended by an edit; a copy nobody has
 * received yet is another matter (SmartMessageChange). **Deliberately
 * bare camelCase fields**: a plain holder.
 */
struct MessageChangeConfig
{
  int messageEditWindowSecs{ 900 };     /**< An own message may be edited this long after it was written: 15 minutes, the typo noticed at once; 0 = no editing. */
  int messageDeleteWindowSecs{ 86400 }; /**< An own message may be deleted for everyone this long after it was written: 24 hours, the working day; 0 = no deleting for everyone. */
};

#endif // MM_MESSAGECHANGECONFIG_H
