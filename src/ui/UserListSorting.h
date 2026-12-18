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

#ifndef MM_USERLISTSORTING_H
#define MM_USERLISTSORTING_H

#include <QObject>
#include <QStringList>

#include <optional>

class PrefixFilterProxyModel;
class QSettings;

/**
 * @class UserListSorting
 * @brief The Users list's order -- online people first, then those reached through a relay, then the offline ones, favorites first inside each, then contacts, then by name; or by name alone -- chosen by the user and kept in `[Users] Sort` (`byReach` or `byName`).
 *
 * **The default, by reach**: who can be reached now is what a user scans
 * the list for, the messaging apps' convention -- on a direct link first,
 * then through a relay ("Online through Massimo"), then offline.
 * **Favorites first inside each level**, never above
 * them: a favorite only orders the list, and whoever wants the favorites
 * alone has the Favorites pill. **Then the contacts**, before the people
 * only met: whom most messages and files go to, a contact still to verify
 * on this network too (the stored relationship, not the effective one).
 * Then the name, case-insensitive and locale-aware. By name alone is the other
 * choice, for someone looking a person up. It sets the Users list's
 * own PrefixFilterProxyModel's sortRoleNames and nothing else: the
 * order follows a peer coming online at once (the proxy's dynamic
 * sort). **The administrator's start** (`beebeep.rc` `[Users] Sort`)
 * wins over the kept choice at each start, never a lock: the person may
 * change it, and the change is kept for a start without the rc's key.
 *
 * **Groups first** (`[Users] GroupsFirst`, on by default): the groups'
 * rows above the people, in the order chosen among themselves; off, a
 * group is placed by that order as a person is (a group counts as online
 * when another member is reachable).
 */
class UserListSorting : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool byName READ isByName WRITE setByName NOTIFY byNameChanged )
  Q_PROPERTY( bool groupsFirst READ isGroupsFirst WRITE setGroupsFirst NOTIFY groupsFirstChanged )

public:
  /**
   * @brief Reads the choice and applies it to proxy.
   * @param settings The process's settings file; must outlive this object.
   * @param proxy The Users list's proxy (Main.cpp's user_list_filter_model); must outlive this object.
   * @param rc_start The administrator's `byReach` or `byName` (RcPolicy::usersSortStart()), over the kept choice; nullopt for none.
   * @param parent Optional QObject parent.
   */
  UserListSorting( QSettings& settings, PrefixFilterProxyModel& proxy, const std::optional<QString>& rc_start = std::nullopt, QObject* parent = nullptr );

  /**
   * @brief The default order's roles of UserListModel, in turn: online, through a relay, favorites, contacts, the name.
   *
   * **One order for every list of people by reach**: the Users list's
   * default and the list from BEEP's header (Main.cpp's
   * default_chat_reach_model) read it here, so the two never disagree.
   */
  [[nodiscard]] static QStringList byReachRoleNames();

  /** @brief True for by name alone, false for byReachRoleNames()'s order (the default). */
  [[nodiscard]] bool isByName() const noexcept;

  /**
   * @brief Chooses the order, persisted, and applies it.
   * @param by_name True for by name alone.
   */
  void setByName( bool by_name );

  /** @brief True while the groups come before the people (the default). */
  [[nodiscard]] bool isGroupsFirst() const noexcept;

  /**
   * @brief Puts the groups first or among the people, persisted, and applies it.
   * @param groups_first True for the groups first.
   */
  void setGroupsFirst( bool groups_first );

signals:
  void byNameChanged();
  void groupsFirstChanged();

private:
  void apply();

  QSettings& m_settings;
  PrefixFilterProxyModel& m_proxy;
  bool m_byName = false;
  bool m_groupsFirst = true;
};

#endif // MM_USERLISTSORTING_H
