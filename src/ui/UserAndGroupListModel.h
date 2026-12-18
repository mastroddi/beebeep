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
#ifndef MM_USERANDGROUPLISTMODEL_H
#define MM_USERANDGROUPLISTMODEL_H

#include <QConcatenateTablesProxyModel>

class UserGroupRowsModel;
class UserListModel;

/**
 * @class UserAndGroupListModel
 * @brief The Users list's rows: the people (UserListModel), then the groups (UserGroupRowsModel), with the roles they share.
 *
 * The circle sections, the filter's pills and the order read this one model;
 * every other list of people reads UserListModel alone.
 */
class UserAndGroupListModel : public QConcatenateTablesProxyModel
{
  Q_OBJECT

public:
  /**
   * @brief Joins people's rows and groups' rows, in that order.
   * @param people The people; must outlive this model.
   * @param groups The groups; must outlive this model.
   * @param parent Optional QObject parent.
   */
  UserAndGroupListModel( UserListModel& people, UserGroupRowsModel& groups, QObject* parent = nullptr );
};

#endif // MM_USERANDGROUPLISTMODEL_H
