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

#ifndef MM_PREFIXFILTERPROXYMODEL_H
#define MM_PREFIXFILTERPROXYMODEL_H

#include "RowFilter.h"

#include <QCollator>
#include <QSortFilterProxyModel>
#include <QString>
#include <QStringList>

/**
 * @class PrefixFilterProxyModel
 * @brief A case-insensitive filter over one role of any QAbstractListModel, for a QML search field.
 *
 * **Deliberately generic across role and source model** rather than two
 * near-duplicate dedicated proxy classes -- filterRoleName is a plain
 * QML-settable role name (e.g. "displayName" on UserListModel, "title" on
 * ChatListModel), resolved against the source model's own roleNames() at
 * filter time. Main.cpp constructs one instance per screen that needs
 * one (ContactsScreen.qml/ChatsScreen.qml), each wired to its own source
 * model and role -- the source models themselves stay registered as their
 * own separate context properties (userListModel/chatListModel) since
 * their own Q_INVOKABLEs (setContact(), createGroup(), ...) aren't
 * something a generic QSortFilterProxyModel forwards; only the ListView's
 * own `model:` binding in either screen points at the proxy instead.
 *
 * **Deliberately hybrid matching, not pure "starts with"**: a short
 * filterPrefix (up to `c_containsMinLength - 1` characters) matches via
 * `startsWith()`, a longer one via `contains()` (see filterAcceptsRow()) --
 * a couple of typed characters are almost always someone starting a name,
 * so `startsWith()` alone stays useful/predictable there, but once enough
 * has been typed to be a deliberate search rather than a prefix, requiring
 * the match to start at position 0 stops finding an otherwise-obvious
 * mid-string hit.
 *
 * The match is RowFilter's, shared with RowFilterProxyModel (the chat
 * list, whose rows move: a filter alone, a move forwarded as a move).
 *
 * filterPrefix empty means "no filtering" (every row accepted), not
 * "match nothing" -- an unset/typo'd filterRoleName degrades the same
 * way, rather than hiding every row on a silent misconfiguration.
 *
 * **requiredRoleName** is a second, independent constraint for a screen's
 * filter pills (ChatsScreen.qml's All / Unread / Groups): when set, a row
 * is accepted only if that role's value is truthy (`QVariant::toBool()`
 * -- a bool as is, an int when non-zero, so "unreadCount" and "isGroup"
 * both work unchanged). Empty means no constraint; an unknown name
 * degrades to unfiltered like filterRoleName does. Combined with the
 * prefix by AND, so a pill narrows what the search field already found.
 * **excludedRoleName** is its opposite, a third constraint set once by
 * Main.cpp rather than by a pill: a row whose role is truthy is left out
 * -- the chat list without its archived chats ("isArchived"), while a
 * second proxy over the same model keeps only them through
 * requiredRoleName. A row whose role changes is filtered again at once
 * (the dynamic filter re-runs on the source's dataChanged()).
 * **sortRoleNames** sorts the rows by those roles in turn (the Users list:
 * online, then favorites, then name -- UserListSorting): a bool role puts
 * true first, anything else compares as text through NameCollator (the
 * system's language, case ignored, numbers by value); the source order breaks the
 * last tie. Empty (the default) keeps the source model's own order, and
 * the sort stays dynamic, so a row whose role changes moves at once.
 * **Deliberately checked again after each event-loop turn the source
 * changed in**: Qt moves a reported row by a binary search among the
 * others, right only while they are in order -- not so for a model fed by
 * CoreClient, which reads a turn's whole published state at once, then
 * hears the turn's signals one row at a time. Only a change to a role the
 * order reads asks for it (a dataChanged with no roles names them all). One pass over the
 * neighbours finds a disorder; only then the rows are sorted again, with a
 * sort hint, so a ListView keeps its place (a reset would scroll it to the
 * top).
 * **sectionRoleName** comes before them: the rows of one section stay
 * together, in the order of its value read as a number, for
 * a ListView's `section.property` -- the Users list grouped by circle
 * (UserCircleSectionModel). countOf() says how many rows a section shows.
 */
class PrefixFilterProxyModel : public QSortFilterProxyModel
{
  Q_OBJECT
  Q_PROPERTY( QString filterRoleName READ filterRoleName WRITE setFilterRoleName NOTIFY filterRoleNameChanged )
  Q_PROPERTY( QString filterPrefix READ filterPrefix WRITE setFilterPrefix NOTIFY filterPrefixChanged )
  Q_PROPERTY( QString requiredRoleName READ requiredRoleName WRITE setRequiredRoleName NOTIFY requiredRoleNameChanged )
  Q_PROPERTY( QString excludedRoleName READ excludedRoleName WRITE setExcludedRoleName NOTIFY excludedRoleNameChanged )
  Q_PROPERTY( QStringList sortRoleNames READ sortRoleNames WRITE setSortRoleNames NOTIFY sortRoleNamesChanged )
  Q_PROPERTY( QString sectionRoleName READ sectionRoleName WRITE setSectionRoleName NOTIFY sectionRoleNameChanged )

public:
  explicit PrefixFilterProxyModel( QObject* parent = Q_NULLPTR );

  [[nodiscard]] QString filterRoleName() const noexcept;
  void setFilterRoleName( const QString& role_name );

  /** @brief A second role the search reads, a row found by either; empty for none. See RowFilter. */
  [[nodiscard]] QString alsoFilterRoleName() const noexcept;
  void setAlsoFilterRoleName( const QString& role_name );

  [[nodiscard]] QString filterPrefix() const noexcept;
  void setFilterPrefix( const QString& prefix );

  [[nodiscard]] QString requiredRoleName() const noexcept;
  void setRequiredRoleName( const QString& role_name );

  [[nodiscard]] QString excludedRoleName() const noexcept;
  void setExcludedRoleName( const QString& role_name );

  /** @brief The roles the rows are sorted by, in turn; empty for the source model's own order. */
  [[nodiscard]] QStringList sortRoleNames() const;

  /**
   * @brief Sorts by role_names in turn -- see this class's comment for how each role compares.
   * @param role_names Role names of the source model; an unknown one is skipped.
   */
  void setSortRoleNames( const QStringList& role_names );

  /** @brief The role whose rows are kept together before any sortRoleNames; empty for none. */
  [[nodiscard]] QString sectionRoleName() const noexcept;
  void setSectionRoleName( const QString& role_name );

  /**
   * @brief How many rows shown have role_name equal to value -- a section header's count.
   * @param role_name A role name of the source model; an unknown one counts nothing.
   * @param value Compared as text: a ListView's `section` is always a string.
   */
  [[nodiscard]] Q_INVOKABLE int countOf( const QString& role_name, const QVariant& value ) const;

signals:
  void filterRoleNameChanged();
  void filterPrefixChanged();
  void requiredRoleNameChanged();
  void excludedRoleNameChanged();
  void sortRoleNamesChanged();
  void sectionRoleNameChanged();

protected:
  [[nodiscard]] bool filterAcceptsRow( int source_row, const QModelIndex& source_parent ) const override;
  [[nodiscard]] bool lessThan( const QModelIndex& source_left, const QModelIndex& source_right ) const override;

private:
  /** @brief The source model's role numbered by name, or -1 when unknown/no source model. */
  [[nodiscard]] int roleForName( const QString& role_name ) const;
  /** @brief The sort again, after sortRoleNames or sectionRoleName changed. */
  void resort();
  /** @brief Listens to the new source model's changes for restoreOrderIfBroken(). */
  void watchSourceOrder();
  /** @brief Asks restoreOrderIfBroken() once, after this event-loop turn. */
  void queueOrderCheck();
  /** @brief Sorts the rows again if two neighbours are out of order -- see this class's comment. */
  void restoreOrderIfBroken();
  /** @brief Resolves sectionRoleName and sortRoleNames against the source model, once until either changes. */
  void resolveSortRoles() const;

  RowFilter m_rowFilter;
  QStringList m_sortRoleNames;
  QString m_sectionRoleName;
  QCollator m_collator;
  QList<QMetaObject::Connection> m_sourceConnections;
  bool m_orderCheckQueued = false;
  // lessThan()'s roles, resolved once: a source's roleNames() builds its hash at each call.
  mutable bool m_sortRolesResolved = false;
  mutable int m_sectionRole = -1;
  mutable QList<int> m_sortRoles;
};

#endif // MM_PREFIXFILTERPROXYMODEL_H
