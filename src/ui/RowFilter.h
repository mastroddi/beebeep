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
#ifndef MM_ROWFILTER_H
#define MM_ROWFILTER_H

#include "NameSearch.h"

#include <QList>
#include <QString>
#include <QStringView>

class QAbstractItemModel;

/**
 * @class RowFilter
 * @brief Which rows of a list model a screen shows: a search on one role or two,
 * one role that must be true, one that must not.
 *
 * The rule both filter proxies share (PrefixFilterProxyModel,
 * RowFilterProxyModel), so a row a search finds is the same in both:
 * - **filterRoleName** + **filterPrefix**: the role's text is found by
 *   the prefix as NameSearch finds a name (each word typed starts one of
 *   its words, a long one anywhere, case and accents ignored). An empty
 *   prefix matches every row.
 * - **alsoFilterRoleName**: a second role the search reads the same way; a
 *   row is found by either (a person by their device's name too).
 * - **requiredRoleName**: the row's role must be truthy
 *   (`QVariant::toBool()`: a bool as is, an int when non-zero).
 * - **excludedRoleName**: the row's role must not be.
 * - **asideRoleName**: nor must this one, but only while nothing is
 *   searched: a search finds what the window shows somewhere else.
 * All must hold. A role name the source does not know degrades to no
 * constraint, never to hiding every row on a misspelling.
 *
 * **Deliberately the roles resolved once per source**: a source's
 * roleNames() builds its hash at each call, and a proxy asks for every
 * row. forgetRoles() after a reset, and a source other than the last one,
 * resolve them again.
 */
class RowFilter
{
public:
  [[nodiscard]] QString filterRoleName() const noexcept;
  /** @return True if the name changed. */
  [[nodiscard]] bool setFilterRoleName( const QString& role_name );

  [[nodiscard]] QString alsoFilterRoleName() const noexcept;
  /** @return True if the name changed. */
  [[nodiscard]] bool setAlsoFilterRoleName( const QString& role_name );

  [[nodiscard]] QString filterPrefix() const noexcept;
  /** @brief Sets the prefix, its blanks at both ends left out. @return True if it changed. */
  [[nodiscard]] bool setFilterPrefix( const QString& prefix );
  /** @brief Whether text is found by the prefix, as a row's role is: what a screen asks of a text it shows besides. */
  [[nodiscard]] bool matches( QStringView text ) const;

  [[nodiscard]] QString requiredRoleName() const noexcept;
  /** @return True if the name changed. */
  [[nodiscard]] bool setRequiredRoleName( const QString& role_name );

  [[nodiscard]] QString excludedRoleName() const noexcept;
  /** @return True if the name changed. */
  [[nodiscard]] bool setExcludedRoleName( const QString& role_name );

  [[nodiscard]] QString asideRoleName() const noexcept;
  /** @return True if the name changed. */
  [[nodiscard]] bool setAsideRoleName( const QString& role_name );

  /** @brief Resolves the role names again at the next use: the source was reset. */
  void forgetRoles() noexcept;

  /** @brief Whether @p source_row of the flat list @p source is shown. */
  [[nodiscard]] bool accepts( const QAbstractItemModel& source, int source_row ) const;

  /** @brief Whether a change to @p roles of @p source can change accepts(); empty roles mean every role. */
  [[nodiscard]] bool readsAnyOf( const QAbstractItemModel& source, const QList<int>& roles ) const;

private:
  void resolveRoles( const QAbstractItemModel& source ) const;

  QString m_filterRoleName;
  QString m_alsoFilterRoleName;
  QString m_filterPrefix;
  NameSearch m_search;
  QString m_requiredRoleName;
  QString m_excludedRoleName;
  QString m_asideRoleName;
  mutable const QAbstractItemModel* mp_resolvedFor = nullptr; /**< Never dereferenced: which source the roles below belong to. */
  mutable int m_filterRole = -1;
  mutable int m_alsoFilterRole = -1;
  mutable int m_requiredRole = -1;
  mutable int m_excludedRole = -1;
  mutable int m_asideRole = -1;
};

#endif // MM_ROWFILTER_H
