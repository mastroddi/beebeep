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
#include "RowFilterProxyModel.h"

#include <QByteArray>
#include <QHash>

#include <algorithm>

RowFilterProxyModel::RowFilterProxyModel( QObject* parent )
 : QAbstractProxyModel( parent )
{
  setObjectName( "RowFilterProxyModel" );
}

void RowFilterProxyModel::setSourceModel( QAbstractItemModel* source_model )
{
  if( source_model == sourceModel() )
    return;

  beginResetModel();
  for( const QMetaObject::Connection& connection : std::as_const( m_sourceConnections ) )
    disconnect( connection );
  m_sourceConnections.clear();
  QAbstractProxyModel::setSourceModel( source_model );
  m_rowFilter.forgetRoles();
  m_sourceRows.clear();
  if( source_model != nullptr )
  {
    m_sourceConnections << connect( source_model, &QAbstractItemModel::rowsInserted, this, &RowFilterProxyModel::onSourceRowsInserted );
    m_sourceConnections << connect( source_model, &QAbstractItemModel::rowsAboutToBeRemoved, this, &RowFilterProxyModel::onSourceRowsAboutToBeRemoved );
    m_sourceConnections << connect( source_model, &QAbstractItemModel::rowsRemoved, this, &RowFilterProxyModel::onSourceRowsRemoved );
    m_sourceConnections << connect( source_model, &QAbstractItemModel::rowsAboutToBeMoved, this, &RowFilterProxyModel::onSourceRowsAboutToBeMoved );
    m_sourceConnections << connect( source_model, &QAbstractItemModel::rowsMoved, this, &RowFilterProxyModel::onSourceRowsMoved );
    m_sourceConnections << connect( source_model, &QAbstractItemModel::dataChanged, this, &RowFilterProxyModel::onSourceDataChanged );
    m_sourceConnections << connect( source_model, &QAbstractItemModel::layoutAboutToBeChanged, this, &RowFilterProxyModel::onSourceLayoutAboutToBeChanged );
    m_sourceConnections << connect( source_model, &QAbstractItemModel::layoutChanged, this, &RowFilterProxyModel::onSourceLayoutChanged );
    m_sourceConnections << connect( source_model, &QAbstractItemModel::modelAboutToBeReset, this, &RowFilterProxyModel::onSourceAboutToBeReset );
    m_sourceConnections << connect( source_model, &QAbstractItemModel::modelReset, this, &RowFilterProxyModel::onSourceReset );
    m_sourceConnections << connect( source_model, &QObject::destroyed, this, [ this ]()
    {
      beginResetModel();
      m_sourceRows.clear();
      endResetModel();
    } );
    m_sourceRows = acceptedRows();
  }
  endResetModel();
}

QString RowFilterProxyModel::filterRoleName() const noexcept
{
  return m_rowFilter.filterRoleName();
}

void RowFilterProxyModel::setFilterRoleName( const QString& role_name )
{
  if( !m_rowFilter.setFilterRoleName( role_name ) )
    return;
  showOnly( acceptedRows() );
  emit filterRoleNameChanged();
}

QString RowFilterProxyModel::filterPrefix() const noexcept
{
  return m_rowFilter.filterPrefix();
}

void RowFilterProxyModel::setFilterPrefix( const QString& prefix )
{
  if( !m_rowFilter.setFilterPrefix( prefix ) )
    return;
  showOnly( acceptedRows() );
  emit filterPrefixChanged();
}

QString RowFilterProxyModel::requiredRoleName() const noexcept
{
  return m_rowFilter.requiredRoleName();
}

void RowFilterProxyModel::setRequiredRoleName( const QString& role_name )
{
  if( !m_rowFilter.setRequiredRoleName( role_name ) )
    return;
  showOnly( acceptedRows() );
  emit requiredRoleNameChanged();
}

QString RowFilterProxyModel::excludedRoleName() const noexcept
{
  return m_rowFilter.excludedRoleName();
}

void RowFilterProxyModel::setExcludedRoleName( const QString& role_name )
{
  if( !m_rowFilter.setExcludedRoleName( role_name ) )
    return;
  showOnly( acceptedRows() );
  emit excludedRoleNameChanged();
}

void RowFilterProxyModel::setAsideRoleName( const QString& role_name )
{
  if( m_rowFilter.setAsideRoleName( role_name ) )
    showOnly( acceptedRows() );
}

int RowFilterProxyModel::rowOf( const QString& role_name, const QVariant& value ) const
{
  const int role = sourceModel() == nullptr ? -1 : sourceModel()->roleNames().key( role_name.toUtf8(), -1 );
  if( role < 0 )
    return -1;

  const QString text = value.toString();
  for( int row = 0; row < m_sourceRows.size(); ++row )
  {
    if( sourceModel()->index( m_sourceRows.at( row ), 0 ).data( role ).toString() == text )
      return row;
  }
  return -1;
}

int RowFilterProxyModel::countOf( const QString& role_name, const QVariant& value ) const
{
  if( sourceModel() == nullptr || role_name.isEmpty() )
    return 0;
  const QByteArray wanted = role_name.toUtf8();
  const QHash<int, QByteArray> role_names = sourceModel()->roleNames();
  const int role = role_names.key( wanted, -1 );
  if( role < 0 )
    return 0;

  const QString text = value.toString();
  int count = 0;
  for( const int source_row : std::as_const( m_sourceRows ) )
  {
    if( sourceModel()->index( source_row, 0 ).data( role ).toString() == text )
      ++count;
  }
  return count;
}

QModelIndex RowFilterProxyModel::index( int row, int column, const QModelIndex& parent ) const
{
  if( parent.isValid() || row < 0 || row >= m_sourceRows.size() || column < 0 || column >= columnCount() )
    return QModelIndex();
  return createIndex( row, column );
}

QModelIndex RowFilterProxyModel::parent( const QModelIndex& ) const
{
  return QModelIndex();
}

QModelIndex RowFilterProxyModel::sibling( int row, int column, const QModelIndex& ) const
{
  return index( row, column );
}

int RowFilterProxyModel::rowCount( const QModelIndex& parent ) const
{
  return parent.isValid() || sourceModel() == nullptr ? 0 : static_cast<int>( m_sourceRows.size() );
}

int RowFilterProxyModel::columnCount( const QModelIndex& parent ) const
{
  return parent.isValid() || sourceModel() == nullptr ? 0 : sourceModel()->columnCount();
}

bool RowFilterProxyModel::hasChildren( const QModelIndex& parent ) const
{
  return !parent.isValid() && rowCount() > 0;
}

QModelIndex RowFilterProxyModel::mapToSource( const QModelIndex& proxy_index ) const
{
  if( !proxy_index.isValid() || proxy_index.model() != this || sourceModel() == nullptr || proxy_index.row() >= m_sourceRows.size() )
    return QModelIndex();
  return sourceModel()->index( m_sourceRows.at( proxy_index.row() ), proxy_index.column() );
}

QModelIndex RowFilterProxyModel::mapFromSource( const QModelIndex& source_index ) const
{
  if( !source_index.isValid() || source_index.model() != sourceModel() || source_index.parent().isValid() )
    return QModelIndex();
  const int row = shownAt( source_index.row() );
  return row < 0 ? QModelIndex() : index( row, source_index.column() );
}

void RowFilterProxyModel::onSourceRowsInserted( const QModelIndex& parent, int first, int last )
{
  if( parent.isValid() )
    return;
  const int count = last - first + 1;
  const int place = placeOf( first );
  for( int row = place; row < m_sourceRows.size(); ++row )
    m_sourceRows[ row ] += count; // the rows after the new ones, still the same rows to the view

  QList<int> shown;
  for( int source_row = first; source_row <= last; ++source_row )
  {
    if( m_rowFilter.accepts( *sourceModel(), source_row ) )
      shown.append( source_row );
  }
  if( shown.isEmpty() )
    return;
  beginInsertRows( QModelIndex(), place, place + static_cast<int>( shown.size() ) - 1 );
  m_sourceRows.insert( place, shown.size(), 0 );
  std::copy( shown.cbegin(), shown.cend(), m_sourceRows.begin() + place );
  endInsertRows();
}

void RowFilterProxyModel::onSourceRowsAboutToBeRemoved( const QModelIndex& parent, int first, int last )
{
  if( parent.isValid() )
    return;
  const int begin = placeOf( first );
  const int end = placeOf( last + 1 );
  if( begin < end )
  {
    beginRemoveRows( QModelIndex(), begin, end - 1 );
    m_removing = true;
  }
}

void RowFilterProxyModel::onSourceRowsRemoved( const QModelIndex& parent, int first, int last )
{
  if( parent.isValid() )
    return;
  const int count = last - first + 1;
  const int begin = placeOf( first );
  const int end = placeOf( last + 1 );
  m_sourceRows.remove( begin, end - begin );
  for( int row = begin; row < m_sourceRows.size(); ++row )
    m_sourceRows[ row ] -= count;
  if( m_removing )
  {
    m_removing = false;
    endRemoveRows();
  }
}

void RowFilterProxyModel::onSourceRowsAboutToBeMoved( const QModelIndex& source_parent, int first, int last, const QModelIndex& destination_parent, int destination )
{
  if( source_parent.isValid() || destination_parent.isValid() )
    return;
  const int begin = placeOf( first );
  const int end = placeOf( last + 1 );
  const int to = placeOf( destination ); // before the first row shown at or after the source's destination, as beginMoveRows() counts
  if( begin < end && ( to < begin || to > end ) )
    m_moving = beginMoveRows( QModelIndex(), begin, end - 1, QModelIndex(), to );
}

void RowFilterProxyModel::onSourceRowsMoved( const QModelIndex& source_parent, int first, int last, const QModelIndex& destination_parent, int destination )
{
  if( source_parent.isValid() || destination_parent.isValid() )
    return;
  const int count = last - first + 1;
  for( int& source_row : m_sourceRows )
  {
    if( destination > last ) // down: the moved rows after the ones they jumped over
    {
      if( source_row >= first && source_row <= last )
        source_row += destination - last - 1;
      else if( source_row > last && source_row < destination )
        source_row -= count;
    }
    else if( destination < first ) // up: the moved rows before the ones they jumped over
    {
      if( source_row >= first && source_row <= last )
        source_row -= first - destination;
      else if( source_row >= destination && source_row < first )
        source_row += count;
    }
  }
  std::sort( m_sourceRows.begin(), m_sourceRows.end() );
  if( m_moving )
  {
    m_moving = false;
    endMoveRows();
  }
}

void RowFilterProxyModel::onSourceDataChanged( const QModelIndex& top_left, const QModelIndex& bottom_right, const QList<int>& roles )
{
  if( !top_left.isValid() || top_left.parent().isValid() )
    return;
  const int first = top_left.row();
  const int last = bottom_right.row();

  if( m_rowFilter.readsAnyOf( *sourceModel(), roles ) )
  {
    for( int source_row = first; source_row <= last; ++source_row )
    {
      const int shown_at = shownAt( source_row );
      const bool accepted = m_rowFilter.accepts( *sourceModel(), source_row );
      if( shown_at >= 0 && !accepted )
      {
        beginRemoveRows( QModelIndex(), shown_at, shown_at );
        m_sourceRows.removeAt( shown_at );
        endRemoveRows();
      }
      else if( shown_at < 0 && accepted )
      {
        const int place = placeOf( source_row );
        beginInsertRows( QModelIndex(), place, place );
        m_sourceRows.insert( place, source_row );
        endInsertRows();
      }
    }
  }

  // The rows shown in a range of the source are next to each other here too.
  const int begin = placeOf( first );
  const int end = placeOf( last + 1 );
  if( begin < end )
    emit dataChanged( index( begin, top_left.column() ), index( end - 1, bottom_right.column() ), roles );
}

void RowFilterProxyModel::onSourceLayoutAboutToBeChanged( const QList<QPersistentModelIndex>& parents, QAbstractItemModel::LayoutChangeHint hint )
{
  Q_UNUSED( parents )
  emit layoutAboutToBeChanged( {}, hint );
  m_layoutProxyIndexes.clear();
  for( const QModelIndex& proxy_index : persistentIndexList() )
    m_layoutProxyIndexes.append( proxy_index );
  m_layoutSourceIndexes.clear();
  m_layoutSourceIndexes.reserve( m_sourceRows.size() );
  for( const int source_row : std::as_const( m_sourceRows ) )
    m_layoutSourceIndexes.append( sourceModel()->index( source_row, 0 ) );
}

void RowFilterProxyModel::onSourceLayoutChanged( const QList<QPersistentModelIndex>& parents, QAbstractItemModel::LayoutChangeHint hint )
{
  Q_UNUSED( parents )
  // The same rows first, where the source put them: a layout change moves rows, it does not add any.
  QList<int> moved_rows;
  moved_rows.reserve( m_layoutSourceIndexes.size() );
  for( const QPersistentModelIndex& source_index : std::as_const( m_layoutSourceIndexes ) )
  {
    if( source_index.isValid() )
      moved_rows.append( source_index.row() );
  }
  std::sort( moved_rows.begin(), moved_rows.end() );
  m_sourceRows = moved_rows;

  for( const QPersistentModelIndex& proxy_index : std::as_const( m_layoutProxyIndexes ) )
  {
    const int was = proxy_index.row();
    const QPersistentModelIndex& source_index = m_layoutSourceIndexes.value( was );
    const int now = source_index.isValid() ? shownAt( source_index.row() ) : -1;
    changePersistentIndex( proxy_index, now < 0 ? QModelIndex() : index( now, proxy_index.column() ) );
  }
  m_layoutProxyIndexes.clear();
  m_layoutSourceIndexes.clear();
  emit layoutChanged( {}, hint );

  // Then what the change of place made a row's filter say, as at any change.
  showOnly( acceptedRows() );
}

void RowFilterProxyModel::onSourceAboutToBeReset()
{
  beginResetModel();
}

void RowFilterProxyModel::onSourceReset()
{
  m_rowFilter.forgetRoles();
  m_sourceRows = acceptedRows();
  endResetModel();
}

QList<int> RowFilterProxyModel::acceptedRows() const
{
  QList<int> rows;
  if( sourceModel() == nullptr )
    return rows;
  const int count = sourceModel()->rowCount();
  for( int source_row = 0; source_row < count; ++source_row )
  {
    if( m_rowFilter.accepts( *sourceModel(), source_row ) )
      rows.append( source_row );
  }
  return rows;
}

void RowFilterProxyModel::showOnly( const QList<int>& accepted )
{
  // The rows to hide, from the end so each run's place still holds.
  int end = static_cast<int>( m_sourceRows.size() );
  while( end > 0 )
  {
    if( std::binary_search( accepted.cbegin(), accepted.cend(), m_sourceRows.at( end - 1 ) ) )
    {
      --end;
      continue;
    }
    int begin = end - 1;
    while( begin > 0 && !std::binary_search( accepted.cbegin(), accepted.cend(), m_sourceRows.at( begin - 1 ) ) )
      --begin;
    beginRemoveRows( QModelIndex(), begin, end - 1 );
    m_sourceRows.remove( begin, end - begin );
    endRemoveRows();
    end = begin;
  }

  // Then the rows to show, each run where it belongs.
  int next = 0;
  while( next < accepted.size() )
  {
    if( shownAt( accepted.at( next ) ) >= 0 )
    {
      ++next;
      continue;
    }
    const int place = placeOf( accepted.at( next ) );
    int after = next + 1;
    while( after < accepted.size() && shownAt( accepted.at( after ) ) < 0 && placeOf( accepted.at( after ) ) == place )
      ++after;
    beginInsertRows( QModelIndex(), place, place + after - next - 1 );
    m_sourceRows.insert( place, after - next, 0 );
    std::copy( accepted.cbegin() + next, accepted.cbegin() + after, m_sourceRows.begin() + place );
    endInsertRows();
    next = after;
  }
}

int RowFilterProxyModel::placeOf( int source_row ) const
{
  return static_cast<int>( std::lower_bound( m_sourceRows.cbegin(), m_sourceRows.cend(), source_row ) - m_sourceRows.cbegin() );
}

int RowFilterProxyModel::shownAt( int source_row ) const
{
  const int place = placeOf( source_row );
  return place < m_sourceRows.size() && m_sourceRows.at( place ) == source_row ? place : -1;
}
