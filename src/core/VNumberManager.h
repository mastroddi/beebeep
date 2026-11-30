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

#ifndef MM_VNUMBERMANAGER_H
#define MM_VNUMBERMANAGER_H

#include <atomic>
#include "CoreTypes.h"

/**
 * @class VNumberManager
 * @brief Thread-safe generator of monotonic VNumber identifiers.
 *
 * A User or a Group needs its VNumber assigned synchronously, before and
 * independently of any database write: a newly resolved peer must be
 * usable immediately to unblock NetworkManager's identity resolution (see
 * Core), and a freshly created Group is referenced by the GUI before it is
 * ever persisted.
 *
 * User and Group ids are minted from **one shared counter**, not two
 * independent ones: GroupManager stores both PrivateGroup entries (keyed
 * directly by their peer's own User VNumber -- see
 * GroupManager::privateGroupForUser()) and CustomGroup entries (keyed by
 * their own minted group id) in the same map, so a User id and a Group id
 * must never collide. A private chat reusing its User's VNumber and a
 * group chat reusing its Group's VNumber were always meant to share one
 * flat id space -- two independent counters starting at the same
 * ID_START would otherwise mint the same value for the first-ever User
 * and the first-ever CustomGroup in any session.
 *
 * ChatMessage deliberately has no counter here: its VNumber is assigned by
 * SQLite's own INTEGER PRIMARY KEY AUTOINCREMENT at insert time (see
 * DatabaseInterface), and cross-network correlation (ACKs, dedup) goes
 * through its own QUuid, never a pre-minted VNumber. The one Default chat
 * is the fixed ID_DEFAULT_CHAT constant, minted nowhere.
 *
 * newTmpId() keeps its own separate counter: nothing durable ever
 * references a tmp id across restarts, and it never shares GroupManager's
 * keyspace, so there is nothing for it to collide with.
 *
 * Counters start at ID_START, leaving the low sentinel values
 * (ID_INVALID, ID_LOCAL_USER, ID_DEFAULT_CHAT) never handed out by
 * accident.
 */
class VNumberManager
{
public:
  VNumberManager();
  ~VNumberManager() = default;

  /**
   * @brief Seeds the shared User/Group counter with the highest VNumber already known to be persisted, of either kind.
   * @param highest_id The maximum User or Group VNumber currently persisted -- the caller passes max(maxUserId, maxGroupId).
   */
  void initializeCounter( VNumber highest_id );

  /** @brief Generates and returns the next unique VNumber for a newly recognized User. */
  VNumber newUserId();

  /** @brief Generates and returns the next unique VNumber for a newly created Group. */
  VNumber newGroupId();

  /**
   * @brief Generates and returns the next unique VNumber for a purely runtime object that is never persisted (e.g. a FileTransfer session).
   *
   * Never seeded from storage: nothing durable ever references this value across restarts, so it always restarts from ID_START.
   */
  VNumber newTmpId();

private:
  std::atomic<VNumber> m_counter;
  std::atomic<VNumber> m_tmpCounter;
};

// Inline Functions
inline VNumber VNumberManager::newUserId() { return ++m_counter; }
inline VNumber VNumberManager::newGroupId() { return ++m_counter; }
inline VNumber VNumberManager::newTmpId() { return ++m_tmpCounter; }

#endif // MM_VNUMBERMANAGER_H
