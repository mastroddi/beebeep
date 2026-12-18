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
#ifndef MM_USERGROUPROWSMODEL_H
#define MM_USERGROUPROWSMODEL_H

#include "CoreTypes.h"

#include <QAbstractListModel>
#include <QList>

class CoreClient;
class Group;

/**
 * @class UserGroupRowsModel
 * @brief The groups we are a member of, as rows of the Users list: one row each, after the people.
 *
 * The Users list joins these rows after UserListModel's
 * (QConcatenateTablesProxyModel), so its filter, its sorting and its circle
 * sections read one model. **Deliberately UserListModel's own roles**: a row
 * answers each as a group would -- its id, name, colour and avatar; not a
 * contact, a favourite or blocked -- with IsGroupRole true and
 * MemberCountRole its members. UserListModel itself stays people only, since
 * the group invitation's page and the counts read it.
 *
 * **A group counts as online when another member is reachable** (online, or
 * reported through a relay), the people's own rule: "Online first" lifts it,
 * the "Online" pill shows it. The default chat (BEEP) is a room, not a group
 * one joins: never a row.
 */
class UserGroupRowsModel : public QAbstractListModel
{
  Q_OBJECT

public:
  /**
   * @brief Lists the custom groups Core published, and follows them and their members' reach.
   * @param client The door to Core; must outlive this model.
   * @param people The Users list's people, whose changes may change a group's reach; must outlive this model.
   * @param parent Optional QObject parent.
   */
  UserGroupRowsModel( CoreClient& client, QAbstractItemModel& people, QObject* parent = nullptr );

  [[nodiscard]] int rowCount( const QModelIndex& parent = QModelIndex() ) const override;
  [[nodiscard]] QVariant data( const QModelIndex& index, int role = Qt::DisplayRole ) const override;
  [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

private:
  /** @brief One group's row as shown: what the roles answer, kept so a change is told only when it is one. */
  struct Row
  {
    VNumber id = ID_INVALID;
    QString name;
    QString colorHex;
    qint64 avatarVersion = 0;
    int memberCount = 0;
    bool online = false;

    [[nodiscard]] bool operator==( const Row& other ) const = default;
  };

  /** @brief A row for group, its reach read from the published users. */
  [[nodiscard]] Row rowOf( const Group& group ) const;
  /** @brief A row for each custom group Core published, by id. */
  [[nodiscard]] QList<Row> currentRows() const;
  /** @brief Reads the groups again: those gone removed, those come inserted, each changed row told -- never a reset. */
  void refresh();

  CoreClient& m_client;
  QList<Row> m_rows;
};

#endif // MM_USERGROUPROWSMODEL_H
