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

#ifndef MM_SHOWNROWVALUES_H
#define MM_SHOWNROWVALUES_H

#include <QAbstractItemModel>
#include <QHash>
#include <QList>
#include <QVariant>

/**
 * @class ShownRowValues
 * @brief What a list's views were last told of each row, by the row's key: a catch-up signals only what differs.
 *
 * The rows there at its making are taken as told. Then it follows the
 * model's own signals: an inserted row and a reset are
 * remembered as they are, a dataChanged() remembers the roles it names (all
 * of them when it names none), a removed row is forgotten. changedRoles()
 * then compares a row with what was remembered, so a model brought to a
 * new state all at once (after a hold) signals the rows and the roles that
 * really changed, and the rest of its rows keep their delegates' bindings
 * untouched.
 *
 * **Deliberately keyed by the row's own id, never its place**: a row moved
 * keeps what its views were told. **A row never told** (none remembered)
 * changes in every role: a first signal is never lost.
 */
class ShownRowValues : public QObject
{
  Q_OBJECT
public:
  /**
   * @param model Followed for its life; must outlive this object or own it.
   * @param key_role The role whose value names a row: an id, read as an unsigned number (a user's or a chat's).
   * @param roles The roles compared: those the views read.
   */
  ShownRowValues( QAbstractItemModel& model, int key_role, QList<int> roles );

  /** @brief Every role compared, in the order given. */
  [[nodiscard]] const QList<int>& roles() const noexcept { return m_roles; }

  /** @brief The roles whose value at row differs from what the views were last told; every role for a row never told. */
  [[nodiscard]] QList<int> changedRoles( int row ) const;

private:
  void remember( int first, int last, const QList<int>& roles );
  void forget( int first, int last );

  QAbstractItemModel& m_model;
  const int m_keyRole;
  const QList<int> m_roles;
  QHash<quint64, QHash<int, QVariant>> m_told; /**< By the row's key (an id): each role's value as last signalled. */
};

#endif // MM_SHOWNROWVALUES_H
