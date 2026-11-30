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

#ifndef MM_USERLIST_H
#define MM_USERLIST_H

#include "User.h"
#include "VNumberSet.h"
#include <QHash>
#include <QList>
#include <QMetaType>

/**
 * @class UserList
 * @brief Container class for managing local and remote P2P network users.
 *
 * Integrated with Qt 6 Meta-Object System for seamless usage in signals, slots, and QVariant.
 * UserList internally utilizes a QHash for O(1) constant-time user lookups.
 */
class UserList
{
  Q_GADGET

public:
  using iterator = QHash<VNumber, User>::iterator;
  using const_iterator = QHash<VNumber, User>::const_iterator;

  UserList() = default;
  ~UserList() = default;

  UserList( const UserList& ) = default;
  UserList( UserList&& ) noexcept = default;
  UserList& operator=( const UserList& ) = default;
  UserList& operator=( UserList&& ) noexcept = default;

  /**
   * @brief Returns an iterator to the beginning of the user collection.
   */
  [[nodiscard]] inline iterator begin() noexcept;

  /**
   * @brief Returns an iterator to the end of the user collection.
   */
  [[nodiscard]] inline iterator end() noexcept;

  /**
   * @brief Returns a constant iterator to the beginning of the user collection.
   */
  [[nodiscard]] inline const_iterator begin() const noexcept;

  /**
   * @brief Returns a constant iterator to the end of the user collection.
   */
  [[nodiscard]] inline const_iterator end() const noexcept;

  /**
   * @brief Returns a constant iterator to the beginning of the user collection.
   */
  [[nodiscard]] inline const_iterator cbegin() const noexcept;

  /**
   * @brief Returns a constant iterator to the end of the user collection.
   */
  [[nodiscard]] inline const_iterator cend() const noexcept;

  /**
   * @brief Checks if a user with the given ID exists in the container.
   * @param user_id The unique user identifier to look up.
   * @return True if the local user or remote user exists, false otherwise.
   */
  [[nodiscard]] inline bool has( VNumber user_id ) const;

  /**
   * @brief Retrieves a user by their unique identifier.
   * @param user_id The unique user identifier to find.
   * @return The matching User object if found, or an invalid User instance if absent.
   */
  [[nodiscard]] User find( VNumber user_id ) const;

  /**
   * @brief Adds a new user or updates an existing user in the registry.
   * @param user The User instance to insert or update.
   */
  inline void set( const User& user );

  /**
   * @brief Merges or updates users from another UserList instance.
   * @param userList The collection of users to integrate.
   */
  void set( const UserList& userList );

  /**
   * @brief Removes a user from the collection.
   * @param user The User instance to remove.
   * @return True if the user was found and removed, false otherwise.
   */
  inline bool remove( const User& user );

  /**
   * @brief Removes all users from the container.
   */
  inline void clear() noexcept;

  /**
   * @brief Returns the total count of registered users.
   */
  [[nodiscard]] inline qsizetype size() const noexcept;

  /**
   * @brief Checks whether the user container is empty.
   */
  [[nodiscard]] inline bool isEmpty() const noexcept;

  /**
   * @brief Creates a subset UserList from a list of user IDs.
   * @param users_id QSet of VNumber (VNumberSet) identifiers to extract.
   * @return A new UserList containing only the valid matching users.
   */
  [[nodiscard]] UserList fromUsersId( const VNumberSet& users_id ) const;

  /**
   * @brief Retrieves all user identifiers contained in this registry.
   * @return QSet of VNumber user IDs (VNumberSet).
   */
  [[nodiscard]] VNumberSet toUsersId() const;

  /**
   * @brief Converts the hash container into a QList of User objects.
   * @param sorted If true, returns the list sorted.
   * @return QList containing all registered users.
   */
  [[nodiscard]] QList<User> toList( bool sorted = false ) const;

  /**
   * @brief Equality comparison operator.
   */
  [[nodiscard]] inline bool operator==( const UserList& other ) const = default;

private:
  QHash<VNumber, User> m_users;
};

// Inline Functions
inline UserList::iterator UserList::begin() noexcept { return m_users.begin(); }
inline UserList::iterator UserList::end() noexcept { return m_users.end(); }
inline UserList::const_iterator UserList::begin() const noexcept { return m_users.begin(); }
inline UserList::const_iterator UserList::end() const noexcept { return m_users.end(); }
inline UserList::const_iterator UserList::cbegin() const noexcept { return m_users.cbegin(); }
inline UserList::const_iterator UserList::cend() const noexcept { return m_users.cend(); }

inline bool UserList::has( VNumber user_id ) const { return m_users.contains( user_id ); }
inline bool UserList::remove( const User& user ) { return m_users.remove( user.id() ); }
inline void UserList::clear() noexcept { m_users.clear(); }
inline qsizetype UserList::size() const noexcept { return m_users.size(); }
inline bool UserList::isEmpty() const noexcept { return m_users.isEmpty(); }
inline void UserList::set( const User& u ) {
  if( u.isValid() )
    m_users.insert( u.id(), u );
}

Q_DECLARE_METATYPE( UserList )

#endif // MM_USERLIST_H
