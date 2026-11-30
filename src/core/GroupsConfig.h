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


#ifndef MM_GROUPSCONFIG_H
#define MM_GROUPSCONFIG_H

/**
 * @struct GroupsConfig
 * @brief The tunable numbers of group membership by invitation.
 *
 * The same four paths as DefaultChatConfig: GroupsConfigStore names them,
 * `beebeep.rc`'s `[Groups]` section, `--param=<name>=<value>` and the
 * console's `set_parameter` set them, and `network_stats` reports them.
 *
 * **Seconds, not days**: a scripted test sets the expiry to a few
 * seconds, and 30 days in milliseconds does not fit the int the stores
 * use. **Deliberately bare camelCase fields**: a plain holder.
 */
struct GroupsConfig
{
  int invitationExpirySecs{ 2592000 }; /**< An invitation not answered this long after it was written is void: 30 days. */
  int groupAutoAddMaxMembers{ 100 };   /**< A group's add-automatically rule invites nobody once its members and pending invitations reach this: the connection budget, as BEEP's cap. */
  int aspectStampFutureYears{ 10 };    /**< A group aspect stamped more than this many years past our clock is not newer, never applied (GroupManager::setStampCeiling()); no ceiling while our clock looks wrong. */
};

#endif // MM_GROUPSCONFIG_H
