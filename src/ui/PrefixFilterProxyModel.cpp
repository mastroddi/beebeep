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

#include "PrefixFilterProxyModel.h"
#include "NameCollator.h"

#include <QAbstractItemModel>

#include <algorithm>

PrefixFilterProxyModel::PrefixFilterProxyModel( QObject* parent )
  : QSortFilterProxyModel( parent ), m_collator( NameCollator::create() )
{
  connect( this, &QAbstractProxyModel::sourceModelChanged, this, &PrefixFilterProxyModel::watchSourceOrder );
}

QString PrefixFilterProxyModel::filterRoleName() const noexcept
{
  return m_rowFilter.filterRoleName();
}

void PrefixFilterProxyModel::setFilterRoleName( const QString& role_name )
{
  if( m_rowFilter.filterRoleName() == role_name )
    return;

  beginFilterChange();
  (void)m_rowFilter.setFilterRoleName( role_name );
  endFilterChange( QSortFilterProxyModel::Direction::Rows ); // filterAcceptsRow() only affects rows
  emit filterRoleNameChanged();
}

QString PrefixFilterProxyModel::alsoFilterRoleName() const noexcept
{
  return m_rowFilter.alsoFilterRoleName();
}

void PrefixFilterProxyModel::setAlsoFilterRoleName( const QString& role_name )
{
  if( m_rowFilter.alsoFilterRoleName() == role_name )
    return;

  beginFilterChange();
  (void)m_rowFilter.setAlsoFilterRoleName( role_name );
  endFilterChange( QSortFilterProxyModel::Direction::Rows ); // filterAcceptsRow() only affects rows
}

QString PrefixFilterProxyModel::filterPrefix() const noexcept
{
  return m_rowFilter.filterPrefix();
}

void PrefixFilterProxyModel::setFilterPrefix( const QString& prefix )
{
  if( m_rowFilter.filterPrefix() == prefix.trimmed() )
    return;

  beginFilterChange();
  (void)m_rowFilter.setFilterPrefix( prefix );
  endFilterChange( QSortFilterProxyModel::Direction::Rows ); // filterAcceptsRow() only affects rows
  emit filterPrefixChanged();
}

QString PrefixFilterProxyModel::requiredRoleName() const noexcept
{
  return m_rowFilter.requiredRoleName();
}

void PrefixFilterProxyModel::setRequiredRoleName( const QString& role_name )
{
  if( m_rowFilter.requiredRoleName() == role_name )
    return;

  beginFilterChange();
  (void)m_rowFilter.setRequiredRoleName( role_name );
  endFilterChange( QSortFilterProxyModel::Direction::Rows ); // filterAcceptsRow() only affects rows
  emit requiredRoleNameChanged();
}

QString PrefixFilterProxyModel::excludedRoleName() const noexcept
{
  return m_rowFilter.excludedRoleName();
}

void PrefixFilterProxyModel::setExcludedRoleName( const QString& role_name )
{
  if( m_rowFilter.excludedRoleName() == role_name )
    return;

  beginFilterChange();
  (void)m_rowFilter.setExcludedRoleName( role_name );
  endFilterChange( QSortFilterProxyModel::Direction::Rows ); // filterAcceptsRow() only affects rows
  emit excludedRoleNameChanged();
}

QStringList PrefixFilterProxyModel::sortRoleNames() const
{
  return m_sortRoleNames;
}

void PrefixFilterProxyModel::setSortRoleNames( const QStringList& role_names )
{
  if( m_sortRoleNames == role_names )
    return;

  m_sortRoleNames = role_names;
  resort();
  emit sortRoleNamesChanged();
}

QString PrefixFilterProxyModel::sectionRoleName() const noexcept
{
  return m_sectionRoleName;
}

void PrefixFilterProxyModel::setSectionRoleName( const QString& role_name )
{
  if( m_sectionRoleName == role_name )
    return;

  m_sectionRoleName = role_name;
  resort();
  emit sectionRoleNameChanged();
}

int PrefixFilterProxyModel::countOf( const QString& role_name, const QVariant& value ) const
{
  const int role = roleForName( role_name );
  if( role < 0 )
    return 0;

  const QString text = value.toString();
  int count = 0;
  for( int row = 0; row < rowCount(); ++row )
  {
    if( data( index( row, 0 ), role ).toString() == text )
      ++count;
  }
  return count;
}

void PrefixFilterProxyModel::resort()
{
  m_sortRolesResolved = false;
  setDynamicSortFilter( true );
  invalidate();
  sort( m_sortRoleNames.isEmpty() && m_sectionRoleName.isEmpty() ? -1 : 0 ); // -1: back to the source order
}

void PrefixFilterProxyModel::watchSourceOrder()
{
  for( const QMetaObject::Connection& connection : std::as_const( m_sourceConnections ) )
    disconnect( connection );
  m_sourceConnections.clear();
  m_sortRolesResolved = false;

  const QAbstractItemModel* source = sourceModel();
  if( source == Q_NULLPTR )
    return;

  // Only a change to a role the order reads can break it: a presence or a typing change costs nothing.
  m_sourceConnections << connect( source, &QAbstractItemModel::dataChanged, this,
                                  [ this ]( const QModelIndex&, const QModelIndex&, const QList<int>& roles )
  {
    if( !roles.isEmpty() )
    {
      if( !m_sortRolesResolved )
        resolveSortRoles();
      const bool touches_order = roles.contains( m_sectionRole )
        || std::any_of( m_sortRoles.cbegin(), m_sortRoles.cend(), [ &roles ]( int role ) { return roles.contains( role ); } );
      if( !touches_order )
        return;
    }
    queueOrderCheck();
  } );
  m_sourceConnections << connect( source, &QAbstractItemModel::rowsInserted, this, &PrefixFilterProxyModel::queueOrderCheck );
  m_sourceConnections << connect( source, &QAbstractItemModel::modelReset, this, [ this ]()
  {
    m_sortRolesResolved = false;
    m_rowFilter.forgetRoles();
  } );
}

void PrefixFilterProxyModel::queueOrderCheck()
{
  if( m_orderCheckQueued || sortColumn() < 0 )
    return;

  m_orderCheckQueued = true;
  QMetaObject::invokeMethod( this, &PrefixFilterProxyModel::restoreOrderIfBroken, Qt::QueuedConnection );
}

void PrefixFilterProxyModel::restoreOrderIfBroken()
{
  m_orderCheckQueued = false;
  const int column = sortColumn();
  if( column < 0 )
    return;

  for( int row = 1; row < rowCount(); ++row )
  {
    if( lessThan( mapToSource( index( row, column ) ), mapToSource( index( row - 1, column ) ) ) )
    {
      const Qt::SortOrder order = sortOrder();
      sort( -1 ); // sort() on the same column and order does nothing
      sort( column, order );
      return;
    }
  }
}

void PrefixFilterProxyModel::resolveSortRoles() const
{
  m_sectionRole = roleForName( m_sectionRoleName );
  m_sortRoles.clear();
  for( const QString& role_name : m_sortRoleNames )
  {
    const int role = roleForName( role_name );
    if( role >= 0 )
      m_sortRoles << role;
  }
  m_sortRolesResolved = sourceModel() != Q_NULLPTR;
}

bool PrefixFilterProxyModel::lessThan( const QModelIndex& source_left, const QModelIndex& source_right ) const
{
  if( !m_sortRolesResolved )
    resolveSortRoles();

  if( m_sectionRole >= 0 )
  {
    const int left_section = source_left.data( m_sectionRole ).toInt();
    const int right_section = source_right.data( m_sectionRole ).toInt();
    if( left_section != right_section )
      return left_section < right_section;
  }

  for( const int role : std::as_const( m_sortRoles ) )
  {
    const QVariant left = source_left.data( role );
    const QVariant right = source_right.data( role );
    if( left.typeId() == QMetaType::Bool || right.typeId() == QMetaType::Bool )
    {
      if( left.toBool() != right.toBool() )
        return left.toBool(); // true first
      continue;
    }

    const int order = m_collator.compare( left.toString(), right.toString() );
    if( order != 0 )
      return order < 0;
  }
  return source_left.row() < source_right.row();
}

int PrefixFilterProxyModel::roleForName( const QString& role_name ) const
{
  if( role_name.isEmpty() || sourceModel() == Q_NULLPTR )
    return -1;

  const QByteArray target_role_name = role_name.toUtf8();
  const QHash<int, QByteArray> role_names = sourceModel()->roleNames();
  for( auto it = role_names.constBegin(); it != role_names.constEnd(); ++it )
  {
    if( it.value() == target_role_name )
      return it.key();
  }
  return -1;
}

bool PrefixFilterProxyModel::filterAcceptsRow( int source_row, const QModelIndex& source_parent ) const
{
  if( sourceModel() == Q_NULLPTR || source_parent.isValid() )
    return true;
  return m_rowFilter.accepts( *sourceModel(), source_row );
}

bool PrefixFilterProxyModel::matches( const QString& text ) const
{
  return m_rowFilter.matches( text );
}
