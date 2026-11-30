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

#ifndef MM_CORESTATEUSERS_H
#define MM_CORESTATEUSERS_H

#include "CircleList.h"
#include "Group.h"
#include "User.h"
#include "UserFacts.h"
#include "UserList.h"
#include "VNumberSet.h"

#include <QHash>
#include <QList>
#include <QStringList>

class Core;

/**
 * @class CoreStateUsers
 * @brief The users and groups as Core held them at the end of a turn: the local user, the remote ones, what Core judged of each, the default group and every other group.
 *
 * One domain of CoreState, rebuilt by CorePublisher whenever one of the
 * domain's signals fired in the turn. The getters keep Core's own names
 * (`findUser()`, `findGroup()`, `remoteUsers()`), so the interface reads it
 * as it read Core.
 *
 * **Deliberately copies of Core's containers, not views into them**: the
 * copies are implicitly shared, so taking one costs a reference count, and
 * Core's next write to that container pays for the separation, on Core's
 * thread. Read from any thread once published: nothing here changes.
 *
 * **Deliberately Core's verdicts on each user too** (UserFacts: a
 * Contact now, blocked, reached through a relay, nearby...), with the
 * room's reach and our circles they depend on: a row and its tags then
 * come from the same turn, and the interface never asks Core a question
 * a model's data() would ask once per row and role. Every signal that
 * changes one of them is relayed in this domain.
 */
class CoreStateUsers
{
public:
  CoreStateUsers() = default;

  /** @brief The domain as Core holds it now, every user judged. Called on Core's thread, by CorePublisher alone. */
  [[nodiscard]] static CoreStateUsers fromCore( const Core& core );

  /**
   * @brief The domain as Core holds it now, judging again only the users changed_user_ids names: the others keep previous's facts.
   *
   * Called on Core's thread, by CorePublisher alone, when every signal of
   * the turn named its users. A named user Core no longer knows loses its
   * facts.
   */
  [[nodiscard]] static CoreStateUsers fromCore( const Core& core, const CoreStateUsers& previous, const VNumberSet& changed_user_ids );

  /** @brief This installation's own user. */
  [[nodiscard]] inline const User& localUser() const noexcept;

  /** @brief Every remote user Core knows. */
  [[nodiscard]] inline const UserList& remoteUsers() const noexcept;

  /** @brief The user user_id names -- the local one for ID_LOCAL_USER -- or an invalid User, as UserManager::findUser(). */
  [[nodiscard]] User findUser( VNumber user_id ) const;

  /** @brief The user uuid names, the local one first, or an invalid User, as UserManager::findUserByUuid(). */
  [[nodiscard]] User findUserByUuid( const QUuid& uuid ) const;

  /** @brief What Core judged of the remote user user_id at the end of the turn; the defaults for one it does not know. */
  [[nodiscard]] const UserFacts& facts( VNumber user_id ) const;

  /** @brief Who a message to the room reaches now, directly or through a relay, as Core::defaultChatReachableUsers(). */
  [[nodiscard]] inline const VNumberSet& defaultChatReachableUsers() const noexcept;

  /** @brief Our circles, in our spelling and order, as Core::circles(). */
  [[nodiscard]] inline const CircleList& circles() const noexcept;

  /** @brief Core::isCirclesLocked(): the administrator's rc sets our circles. */
  [[nodiscard]] inline bool isCirclesLocked() const noexcept;

  /** @brief Core::circlesOnEveryNetwork(): circles count on every network, public ones too. */
  [[nodiscard]] inline bool circlesOnEveryNetwork() const noexcept;

  /** @brief Core::isCirclesOnEveryNetworkLocked(): the administrator's rc sets it. */
  [[nodiscard]] inline bool isCirclesOnEveryNetworkLocked() const noexcept;

  /** @brief The chat with all contacts. */
  [[nodiscard]] inline const Group& defaultGroup() const noexcept;

  /** @brief The group group_id names, the default one included, or an invalid Group, as GroupManager::findGroup(). */
  [[nodiscard]] Group findGroup( VNumber group_id ) const;

  /** @brief The group group_uuid names, the default one first, or an invalid Group, as GroupManager::findGroupByUuid(). */
  [[nodiscard]] Group findGroupByUuid( const QUuid& group_uuid ) const;

  /** @brief Every group but the default one, custom and private, by local id. */
  [[nodiscard]] inline const QHash<VNumber, Group>& groups() const noexcept;

  /** @brief The custom groups alone, as GroupManager::customGroups(). */
  [[nodiscard]] QList<Group> customGroups() const;

  /** @brief Where this state's facts say otherwise than whole's: one line per user and fact, "user 12: blocked"; empty when they agree. */
  [[nodiscard]] QStringList factsDifferences( const CoreStateUsers& whole ) const;

private:
  /** @brief The domain without a single user's facts: Core's containers, copied. */
  [[nodiscard]] static CoreStateUsers containersOf( const Core& core );

  /** @brief What Core judges of user now. */
  [[nodiscard]] static UserFacts factsOf( const Core& core, const User& user );

  User m_localUser;
  UserList m_remoteUsers;
  QHash<VNumber, UserFacts> m_facts; /**< One per remote user. */
  VNumberSet m_defaultChatReachableUsers;
  CircleList m_circles;
  bool m_circlesLocked{ false };
  bool m_circlesOnEveryNetwork{ false };
  bool m_circlesOnEveryNetworkLocked{ false };
  Group m_defaultGroup;
  QHash<VNumber, Group> m_groups;
};

inline const User& CoreStateUsers::localUser() const noexcept { return m_localUser; }
inline const UserList& CoreStateUsers::remoteUsers() const noexcept { return m_remoteUsers; }
inline const VNumberSet& CoreStateUsers::defaultChatReachableUsers() const noexcept { return m_defaultChatReachableUsers; }
inline const CircleList& CoreStateUsers::circles() const noexcept { return m_circles; }
inline bool CoreStateUsers::isCirclesLocked() const noexcept { return m_circlesLocked; }
inline bool CoreStateUsers::circlesOnEveryNetwork() const noexcept { return m_circlesOnEveryNetwork; }
inline bool CoreStateUsers::isCirclesOnEveryNetworkLocked() const noexcept { return m_circlesOnEveryNetworkLocked; }
inline const Group& CoreStateUsers::defaultGroup() const noexcept { return m_defaultGroup; }
inline const QHash<VNumber, Group>& CoreStateUsers::groups() const noexcept { return m_groups; }

#endif // MM_CORESTATEUSERS_H
