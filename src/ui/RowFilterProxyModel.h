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
#ifndef MM_ROWFILTERPROXYMODEL_H
#define MM_ROWFILTERPROXYMODEL_H

#include "RowFilter.h"

#include <QAbstractProxyModel>
#include <QList>
#include <QPersistentModelIndex>

/**
 * @class RowFilterProxyModel
 * @brief The rows of a flat list model a screen shows, in the source's own
 * order, a source's move reaching the view as a move.
 *
 * What a QML ListView over a list whose rows move needs: the chat list,
 * where a chat with a new message moves among the others. A
 * QSortFilterProxyModel turns a source's rowsMoved into a layoutChanged
 * with no hint, which a ListView's delegate model answers like a reset --
 * every visible row destroyed and made again, the keyboard focus on a row
 * lost, at each message. Here the delegate follows its row.
 *
 * The filter is RowFilter's, the properties are PrefixFilterProxyModel's
 * of the same names, so a screen's QML binds either one. No sort: the
 * order is the source's, by construction -- a list sorted by the proxy
 * takes PrefixFilterProxyModel.
 *
 * Each source signal, and what the view hears of it:
 * - **rowsAboutToBeInserted**: nothing; the new rows are filtered once
 *   they are there to be read.
 * - **rowsInserted**: the inserted rows that pass, as one insert.
 * - **rowsAboutToBeRemoved/rowsRemoved**: the removed rows shown, as one
 *   remove.
 * - **rowsAboutToBeMoved/rowsMoved**: the moved rows shown, as one move.
 *   Being shown depends on a row's roles, never on its place, so a move
 *   never shows or hides a row; a move of no row shown says nothing.
 * - **dataChanged**: a row whose filter roles changed is shown or hidden
 *   (an insert or a remove), then the change over the rows shown in the
 *   range, which are contiguous here as in the source.
 * - **layoutAboutToBeChanged/layoutChanged**: forwarded with the source's
 *   hint, the rows filtered again, every persistent index moved to its row.
 * - **modelAboutToBeReset/modelReset**: a reset, the roles resolved again.
 * A filter property's change hides and shows rows by removes and inserts,
 * never a reset: a ListView keeps its place while a search is typed.
 *
 * Persistent indexes follow their rows through each of these: Qt moves
 * them for an insert, a remove and a move; a layout change moves them
 * here, by the source's own persistent indexes.
 *
 * **Deliberately a flat list only**: column 0, no parent, as every list
 * model a screen shows here. A row map from proxy to source, sorted, is
 * the whole state: a source row is found by a binary search.
 */
class RowFilterProxyModel : public QAbstractProxyModel
{
  Q_OBJECT
  Q_PROPERTY( QString filterRoleName READ filterRoleName WRITE setFilterRoleName NOTIFY filterRoleNameChanged )
  Q_PROPERTY( QString filterPrefix READ filterPrefix WRITE setFilterPrefix NOTIFY filterPrefixChanged )
  Q_PROPERTY( QString requiredRoleName READ requiredRoleName WRITE setRequiredRoleName NOTIFY requiredRoleNameChanged )
  Q_PROPERTY( QString excludedRoleName READ excludedRoleName WRITE setExcludedRoleName NOTIFY excludedRoleNameChanged )

public:
  explicit RowFilterProxyModel( QObject* parent = nullptr );

  void setSourceModel( QAbstractItemModel* source_model ) override;

  [[nodiscard]] QString filterRoleName() const noexcept;
  void setFilterRoleName( const QString& role_name );

  [[nodiscard]] QString filterPrefix() const noexcept;
  void setFilterPrefix( const QString& prefix );

  [[nodiscard]] QString requiredRoleName() const noexcept;
  void setRequiredRoleName( const QString& role_name );

  [[nodiscard]] QString excludedRoleName() const noexcept;
  void setExcludedRoleName( const QString& role_name );

  /** @brief The role of the rows that only a search shows (RowFilter); set once, by Main.cpp. */
  void setAsideRoleName( const QString& role_name );

  /**
   * @brief How many rows shown have role_name equal to value -- a section header's count.
   * @param role_name A role name of the source model; an unknown one counts nothing.
   * @param value Compared as text: a ListView's `section` is always a string.
   */
  [[nodiscard]] Q_INVOKABLE int countOf( const QString& role_name, const QVariant& value ) const;

  /** @brief The first row shown whose role_name equals value, compared as countOf() does; -1 when none is shown. */
  [[nodiscard]] Q_INVOKABLE int rowOf( const QString& role_name, const QVariant& value ) const;

  [[nodiscard]] QModelIndex index( int row, int column, const QModelIndex& parent = QModelIndex() ) const override;
  [[nodiscard]] QModelIndex parent( const QModelIndex& child ) const override;
  [[nodiscard]] QModelIndex sibling( int row, int column, const QModelIndex& idx ) const override;
  [[nodiscard]] int rowCount( const QModelIndex& parent = QModelIndex() ) const override;
  [[nodiscard]] int columnCount( const QModelIndex& parent = QModelIndex() ) const override;
  [[nodiscard]] bool hasChildren( const QModelIndex& parent = QModelIndex() ) const override;
  [[nodiscard]] QModelIndex mapToSource( const QModelIndex& proxy_index ) const override;
  [[nodiscard]] QModelIndex mapFromSource( const QModelIndex& source_index ) const override;

signals:
  void filterRoleNameChanged();
  void filterPrefixChanged();
  void requiredRoleNameChanged();
  void excludedRoleNameChanged();

private:
  // The source's signals, each as this class's comment says.
  void onSourceRowsInserted( const QModelIndex& parent, int first, int last );
  void onSourceRowsAboutToBeRemoved( const QModelIndex& parent, int first, int last );
  void onSourceRowsRemoved( const QModelIndex& parent, int first, int last );
  void onSourceRowsAboutToBeMoved( const QModelIndex& source_parent, int first, int last, const QModelIndex& destination_parent, int destination );
  void onSourceRowsMoved( const QModelIndex& source_parent, int first, int last, const QModelIndex& destination_parent, int destination );
  void onSourceDataChanged( const QModelIndex& top_left, const QModelIndex& bottom_right, const QList<int>& roles );
  void onSourceLayoutAboutToBeChanged( const QList<QPersistentModelIndex>& parents, QAbstractItemModel::LayoutChangeHint hint );
  void onSourceLayoutChanged( const QList<QPersistentModelIndex>& parents, QAbstractItemModel::LayoutChangeHint hint );
  void onSourceAboutToBeReset();
  void onSourceReset();

  /** @brief Every source row RowFilter accepts, in order. */
  [[nodiscard]] QList<int> acceptedRows() const;
  /** @brief Brings the rows shown to @p accepted by removes, then inserts: what a filter's change does. */
  void showOnly( const QList<int>& accepted );
  /** @brief The first place in the map whose source row is at least @p source_row. */
  [[nodiscard]] int placeOf( int source_row ) const;
  /** @brief The place of @p source_row in the map, or -1 when it is not shown. */
  [[nodiscard]] int shownAt( int source_row ) const;

  RowFilter m_rowFilter;
  QList<int> m_sourceRows;                /**< Proxy row -> source row, ascending. */
  QList<QMetaObject::Connection> m_sourceConnections;
  bool m_removing = false;                /**< Between a source's rowsAboutToBeRemoved and rowsRemoved: a remove is open. */
  bool m_moving = false;                  /**< Between a source's rowsAboutToBeMoved and rowsMoved: a move is open. */
  QList<QPersistentModelIndex> m_layoutProxyIndexes;  /**< At a layout change: the persistent indexes to move ... */
  QList<QPersistentModelIndex> m_layoutSourceIndexes; /**< ... and the source rows they stood for. */
};

#endif // MM_ROWFILTERPROXYMODEL_H
