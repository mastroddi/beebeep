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

#ifndef MM_USERCIRCLESECTIONMODEL_H
#define MM_USERCIRCLESECTIONMODEL_H

#include "CircleList.h"

#include <QAbstractListModel>
#include <QList>
#include <QStringList>

class CoreClient;
class CoreStateUsers;
class QSettings;
class UserListModel;

/**
 * @class UserCircleSectionModel
 * @brief The Users list grouped by circle: each person repeated under every circle we share with it, "Others" last -- the option "Group people by circle", kept in `[Circles] GroupUsersByCircle`.
 *
 * Sits between UserListModel and the Users list's PrefixFilterProxyModel,
 * which filters what this model gives and keeps its sections together
 * (its sectionRoleName, "circleSection"). Every role of UserListModel is
 * forwarded as it is, plus CircleSectionRole: the circle's place in our
 * list (Core::circles()), or our number of circles for "Others" -- a
 * relay, a peer known from before sharing none, one known out of our
 * sight (Core::isUserKnownOutOfSight()) whatever circles its row saved.
 * sectionTitles names them in that order.
 *
 * **Deliberately a person under each circle we share**, as the Workgroups
 * of BeeBEEP 5 showed them, rather than one row under its first circle:
 * whoever opens "Reception" expects to find every receptionist there. So
 * UserListModel stays one row per person -- the count, the detail, every
 * other list read it -- and only this model repeats the rows. **A number,
 * not the name, is the section**: the order is ours, not the alphabet's,
 * and a circle named "Others" stays apart from the last section.
 *
 * Grouped only while the option is on and we have circles (grouped);
 * otherwise every person is one row of section 0 and the list reads as
 * before. The option is kept whatever our circles: removing the last one
 * and adding one again finds the list grouped as it was.
 *
 * A peer's circles are read again whenever its row changes (a fresh
 * UserPreferences comes as UserListModel's dataChanged()): when the
 * circles we share changed, its rows are removed and inserted again,
 * otherwise the change is forwarded. Our own circles changing regroups
 * the whole list.
 *
 * **The groups' rows** (UserGroupRowsModel's, IsGroupRole) are a section of
 * their own, "Groups": the first with groupsFirst (UserListSorting's "Groups
 * first"), the last otherwise; the circles' sections then follow or precede
 * it. Without a group row the sections are the circles' and "Others" alone.
 */
class UserCircleSectionModel : public QAbstractListModel
{
  Q_OBJECT
  /** @brief The option "Group people by circle", kept across starts. */
  Q_PROPERTY( bool groupByCircle READ isGroupByCircle WRITE setGroupByCircle NOTIFY groupByCircleChanged )
  /** @brief True while we have circles: the option is offered only then. */
  Q_PROPERTY( bool available READ isAvailable NOTIFY availableChanged )
  /** @brief The list is grouped now: the option on and circles to group by. */
  Q_PROPERTY( bool grouped READ isGrouped NOTIFY groupedChanged )
  /** @brief Each section's title by CircleSectionRole: our circles, then "Others", "Groups" first or last; empty while not grouped. */
  Q_PROPERTY( QStringList sectionTitles READ sectionTitles NOTIFY sectionTitlesChanged )
  /** @brief The sections that are our circles, from firstCircleSection on: a header draws the circle's mark only over them. */
  Q_PROPERTY( int firstCircleSection READ circleOffset NOTIFY sectionTitlesChanged )
  Q_PROPERTY( int circleSectionCount READ circleSectionCount NOTIFY sectionTitlesChanged )

public:
  enum Role
  {
    CircleSectionRole = Qt::UserRole + 500, /**< The section's place in sectionTitles: our circles in our order, then "Others", "Groups" first or last; 0 while not grouped. Past UserListModel's own roles. */
  };

  /**
   * @brief Reads the option and follows source and the circles Core published.
   * @param client The door to Core; must outlive this model.
   * @param source The Users list's people and groups (UserListModel's roles); must outlive this model.
   * @param settings The process's settings file; must outlive this model.
   * @param parent Optional QObject parent.
   */
  UserCircleSectionModel( CoreClient& client, QAbstractItemModel& source, QSettings& settings, QObject* parent = nullptr );

  [[nodiscard]] bool isGroupByCircle() const noexcept;

  /**
   * @brief Turns the option on or off, persisted; the list regroups at once.
   * @param group_by_circle True to group the list by circle.
   */
  void setGroupByCircle( bool group_by_circle );

  /**
   * @brief Puts the groups' section first or last, as the list's "Groups first"; the list regroups at once.
   * @param groups_first True for the groups' section first.
   */
  void setGroupsFirst( bool groups_first );

  [[nodiscard]] bool isAvailable() const;
  [[nodiscard]] bool isGrouped() const noexcept;
  [[nodiscard]] QStringList sectionTitles() const;
  /** @brief Where the circles' sections start: 1 behind "Groups" first, 0 otherwise. */
  [[nodiscard]] int circleOffset() const noexcept;
  /** @brief How many sections are our circles; 0 while not grouped. */
  [[nodiscard]] int circleSectionCount() const noexcept;

  [[nodiscard]] int rowCount( const QModelIndex& parent = QModelIndex() ) const override;
  [[nodiscard]] QVariant data( const QModelIndex& index, int role = Qt::DisplayRole ) const override;
  [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

signals:
  void groupByCircleChanged();
  void availableChanged();
  void groupedChanged();
  void sectionTitlesChanged();

private:
  /** @brief The sections source_row belongs under: the circles we share, in our order, or "Others", or "Groups" for a group; {0} while not grouped. */
  [[nodiscard]] QList<int> sectionsOf( int source_row ) const;
  /** @brief True when a row of the source is a group's: the list then has the "Groups" section. */
  [[nodiscard]] bool sourceHasGroups() const;
  /** @brief regroup() when the source gained its first group or lost its last, which moves every section. */
  void regroupIfGroupsCame();
  /** @brief This model's first row for source_row: the rows of the source rows before it. */
  [[nodiscard]] int firstRowOf( int source_row ) const;
  /** @brief m_rows again from m_sections. */
  void rebuildRows();
  /** @brief Every row again, after our circles or the option changed. */
  void regroup();

  void onSourceRowsInserted( const QModelIndex& parent, int first, int last );
  void onSourceRowsAboutToBeRemoved( const QModelIndex& parent, int first, int last );
  void onSourceRowsRemoved( const QModelIndex& parent, int first, int last );
  void onSourceDataChanged( const QModelIndex& top_left, const QModelIndex& bottom_right, const QList<int>& roles );

  /** @brief One row of this model: the source row it repeats and its section. */
  struct Row
  {
    int sourceRow = 0;
    int section = 0;
  };

  CoreClient& m_client;
  QAbstractItemModel& m_source;
  QSettings& m_settings;
  bool m_groupByCircle = false;
  bool m_grouped = false;
  bool m_groupsFirst = true;
  /** @brief sourceHasGroups() when last regrouped. */
  bool m_hasGroups = false;
  /** @brief Our circles when last regrouped: the sections, in their order. */
  CircleList m_circles;
  /** @brief Per source row, the sections it is listed under -- never empty. */
  QList<QList<int>> m_sections;
  QList<Row> m_rows;
};

#endif // MM_USERCIRCLESECTIONMODEL_H
