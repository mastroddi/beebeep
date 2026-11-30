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

#ifndef MM_USERMANAGER_H
#define MM_USERMANAGER_H

#include "UserList.h"

/**
 * @class UserManager
 * @brief State repository for managing the local user profile and remote network peers.
 *
 * Maintains explicit separation between the local user instance and remote peers.
 */
class UserManager
{
public:
  /** @brief Default constructor. */
  UserManager() = default;

  /** @brief Default destructor. */
  ~UserManager() = default;

  // Disable copy and assignment
  UserManager( const UserManager& ) = delete;
  UserManager& operator=( const UserManager& ) = delete;
  UserManager( UserManager&& ) = delete;
  UserManager& operator=( UserManager&& ) = delete;

  // Local User Accessors
  /** @brief Returns const reference to local user. */
  [[nodiscard]] inline const User& localUser() const;

  /** @brief Returns non-const reference to local user. */
  [[nodiscard]] inline User& localUser();

  /** @brief Sets or updates the local user object. */
  inline void setLocalUser( const User& u );

  // Remote Users & General Management
  /** @brief Adds or updates a user in the repository. */
  void setUser( const User& u );

  /** @brief Removes a remote user from the repository. */
  inline bool removeUser( const User& u );

  /** @brief Clears all remote users while preserving the local user. */
  inline void clearRemoteUsers();

  /** @brief Returns const reference to internal remote UserList. */
  [[nodiscard]] inline const UserList& remoteUsers() const;

  /** @brief Searches for a user (local or remote) by numeric identifier. */
  [[nodiscard]] inline User findUser( VNumber user_id ) const;

  /** @brief Searches for a user (local or remote) by UUID string. */
  [[nodiscard]] User findUserByUuid( const QUuid& uuid ) const;

  /** @brief Searches for a user (local or remote) by network address. */
  [[nodiscard]] User findUserByNetworkAddress( const NetworkAddress& net_addr ) const;

  /** @brief Returns list of remote users flagged with `UserRole::Helper`. */
  [[nodiscard]] UserList helpers() const;

  /** @brief Number of remote users currently User::Online -- never counts the local user, same as remoteUsers() itself. */
  [[nodiscard]] int countOnlineUsers() const;

private:
  User m_localUser;
  UserList m_remoteUsers;

};

// Inline Functions
inline const User& UserManager::localUser() const { return m_localUser; }
inline User& UserManager::localUser() { return m_localUser; }
inline void UserManager::setLocalUser( const User& u ) { m_localUser = u; }
inline const UserList& UserManager::remoteUsers() const { return m_remoteUsers; }
inline void UserManager::clearRemoteUsers() { m_remoteUsers.clear(); }
inline bool UserManager::removeUser( const User& u ) {
  return u.isLocal() ? false : m_remoteUsers.remove( u );
}
inline User UserManager::findUser( VNumber user_id ) const {
  return user_id == ID_LOCAL_USER ? m_localUser : m_remoteUsers.find( user_id );
}

#endif // MM_USERMANAGER_H
