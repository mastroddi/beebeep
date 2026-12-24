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

#include "ShownRowValues.h"

ShownRowValues::ShownRowValues( QAbstractItemModel& model, int key_role, QList<int> roles )
 : QObject( &model ),
   m_model( model ),
   m_keyRole( key_role ),
   m_roles( std::move( roles ) )
{
  setObjectName( QStringLiteral( "ShownRowValues" ) );
  remember( 0, m_model.rowCount() - 1, {} ); // the rows there now: their views read them as they are
  connect( &model, &QAbstractItemModel::rowsInserted, this, [ this ]( const QModelIndex&, int first, int last ) { remember( first, last, {} ); } );
  connect( &model, &QAbstractItemModel::rowsAboutToBeRemoved, this, [ this ]( const QModelIndex&, int first, int last ) { forget( first, last ); } );
  connect( &model, &QAbstractItemModel::dataChanged, this, [ this ]( const QModelIndex& top_left, const QModelIndex& bottom_right, const QList<int>& roles )
  {
    remember( top_left.row(), bottom_right.row(), roles );
  } );
  connect( &model, &QAbstractItemModel::modelReset, this, [ this ]()
  {
    m_told.clear();
    remember( 0, m_model.rowCount() - 1, {} );
  } );
}

QList<int> ShownRowValues::changedRoles( int row ) const
{
  const QModelIndex index = m_model.index( row, 0 );
  const auto told = m_told.constFind( index.data( m_keyRole ).toULongLong() );
  if( told == m_told.cend() )
    return m_roles;
  QList<int> changed;
  for( const int role : m_roles )
  {
    const auto value = told->constFind( role );
    if( value == told->cend() || *value != index.data( role ) )
      changed.append( role );
  }
  return changed;
}

void ShownRowValues::remember( int first, int last, const QList<int>& roles )
{
  for( int row = first; row <= last; ++row )
  {
    const QModelIndex index = m_model.index( row, 0 );
    QHash<int, QVariant>& told = m_told[ index.data( m_keyRole ).toULongLong() ];
    for( const int role : roles.isEmpty() ? m_roles : roles )
    {
      if( m_roles.contains( role ) )
        told.insert( role, index.data( role ) );
    }
  }
}

void ShownRowValues::forget( int first, int last )
{
  for( int row = first; row <= last; ++row )
    m_told.remove( m_model.index( row, 0 ).data( m_keyRole ).toULongLong() );
}
