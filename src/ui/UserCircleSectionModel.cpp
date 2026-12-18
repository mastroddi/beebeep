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

#include "UserCircleSectionModel.h"

#include "CoreClient.h"
#include "Log.h"
#include "UserListModel.h"

#include <QSettings>

namespace
{
constexpr auto c_groupUsersByCircleKey = "Circles/GroupUsersByCircle";
}

UserCircleSectionModel::UserCircleSectionModel( CoreClient& client, QAbstractItemModel& source, QSettings& settings, QObject* parent )
 : QAbstractListModel( parent ),
   m_client( client ),
   m_source( source ),
   m_settings( settings )
{
  setObjectName( QStringLiteral( "UserCircleSectionModel" ) );
  m_groupByCircle = m_settings.value( QLatin1String( c_groupUsersByCircleKey ), false ).toBool();
  regroup();

  connect( &m_client, &CoreClient::circlesChanged, this, &UserCircleSectionModel::regroup );
  connect( &m_source, &QAbstractItemModel::rowsInserted, this, &UserCircleSectionModel::onSourceRowsInserted );
  connect( &m_source, &QAbstractItemModel::rowsAboutToBeRemoved, this, &UserCircleSectionModel::onSourceRowsAboutToBeRemoved );
  connect( &m_source, &QAbstractItemModel::rowsRemoved, this, &UserCircleSectionModel::onSourceRowsRemoved );
  connect( &m_source, &QAbstractItemModel::dataChanged, this, &UserCircleSectionModel::onSourceDataChanged );
  connect( &m_source, &QAbstractItemModel::modelReset, this, &UserCircleSectionModel::regroup );
  // UserListModel neither moves rows nor changes its layout; were it ever to, everything is read again.
  connect( &m_source, &QAbstractItemModel::rowsMoved, this, &UserCircleSectionModel::regroup );
  connect( &m_source, &QAbstractItemModel::layoutChanged, this, &UserCircleSectionModel::regroup );
}

bool UserCircleSectionModel::isGroupByCircle() const noexcept
{
  return m_groupByCircle;
}

void UserCircleSectionModel::setGroupsFirst( bool groups_first )
{
  if( m_groupsFirst == groups_first )
    return;

  m_groupsFirst = groups_first;
  regroup();
}

void UserCircleSectionModel::setGroupByCircle( bool group_by_circle )
{
  if( m_groupByCircle == group_by_circle )
    return;

  m_groupByCircle = group_by_circle;
  m_settings.setValue( QLatin1String( c_groupUsersByCircleKey ), group_by_circle );
  qCDebug( lcApp ) << qPrintable( objectName() ) << "groups the Users list by circle:" << group_by_circle;
  emit groupByCircleChanged();
  regroup();
}

bool UserCircleSectionModel::isAvailable() const
{
  return !m_circles.isEmpty();
}

bool UserCircleSectionModel::isGrouped() const noexcept
{
  return m_grouped;
}

QStringList UserCircleSectionModel::sectionTitles() const
{
  if( !m_grouped )
    return {};

  QStringList titles = m_circles.texts();
  //: The section of people who are in no circle.
  titles << tr( "Others" );
  if( m_hasGroups )
  {
    //: The section of the groups in the Users list grouped by circle.
    const QString groups = tr( "Groups" );
    if( m_groupsFirst )
      titles.prepend( groups );
    else
      titles.append( groups );
  }
  return titles;
}

int UserCircleSectionModel::rowCount( const QModelIndex& parent ) const
{
  if( parent.isValid() )
    return 0;

  return static_cast<int>( m_rows.size() );
}

QVariant UserCircleSectionModel::data( const QModelIndex& index, int role ) const
{
  if( !index.isValid() || index.row() < 0 || index.row() >= m_rows.size() )
    return QVariant();

  const Row& row = m_rows.at( index.row() );
  if( role == CircleSectionRole )
    return row.section;

  return m_source.data( m_source.index( row.sourceRow, 0 ), role );
}

QHash<int, QByteArray> UserCircleSectionModel::roleNames() const
{
  QHash<int, QByteArray> role_names = m_source.roleNames();
  role_names.insert( CircleSectionRole, "circleSection" );
  return role_names;
}

QList<int> UserCircleSectionModel::sectionsOf( int source_row ) const
{
  if( !m_grouped )
    return { 0 };

  const QModelIndex source_index = m_source.index( source_row, 0 );
  const int others = circleOffset() + static_cast<int>( m_circles.size() );
  if( m_source.data( source_index, UserListModel::IsGroupRole ).toBool() )
    return { m_groupsFirst ? 0 : others + 1 };
  const VNumber user_id = m_source.data( source_index, UserListModel::UserIdRole ).value<VNumber>();
  // Out of our sight by what it declared lately, whatever circles its row saved.
  const CoreStateUsers& users = m_client.state().users();
  if( users.facts( user_id ).knownOutOfSight )
    return { others };
  const CircleList theirs = users.findUser( user_id ).preferences().circles(); // findUser() returns a copy
  QList<int> sections;
  for( int i = 0; i < m_circles.size(); ++i )
  {
    if( theirs.contains( m_circles.names().at( i ).text() ) )
      sections.append( circleOffset() + i );
  }
  if( sections.isEmpty() )
    sections.append( others );
  return sections;
}

bool UserCircleSectionModel::sourceHasGroups() const
{
  for( int source_row = m_source.rowCount() - 1; source_row >= 0; --source_row ) // the groups' rows come last
  {
    if( m_source.data( m_source.index( source_row, 0 ), UserListModel::IsGroupRole ).toBool() )
      return true;
  }
  return false;
}

int UserCircleSectionModel::circleOffset() const noexcept
{
  return m_hasGroups && m_groupsFirst ? 1 : 0;
}

int UserCircleSectionModel::circleSectionCount() const noexcept
{
  return m_grouped ? static_cast<int>( m_circles.size() ) : 0;
}

void UserCircleSectionModel::regroupIfGroupsCame()
{
  if( sourceHasGroups() != m_hasGroups )
    regroup();
}

int UserCircleSectionModel::firstRowOf( int source_row ) const
{
  int first = 0;
  for( int i = 0; i < source_row; ++i )
    first += static_cast<int>( m_sections.at( i ).size() );
  return first;
}

void UserCircleSectionModel::rebuildRows()
{
  m_rows.clear();
  for( int source_row = 0; source_row < m_sections.size(); ++source_row )
  {
    for( int section : m_sections.at( source_row ) )
      m_rows.append( { source_row, section } );
  }
}

void UserCircleSectionModel::regroup()
{
  const bool was_available = isAvailable();
  const bool was_grouped = m_grouped;
  const QStringList old_titles = sectionTitles();

  beginResetModel();
  m_circles = m_client.state().users().circles();
  m_grouped = m_groupByCircle && !m_circles.isEmpty();
  m_hasGroups = sourceHasGroups();
  m_sections.clear();
  for( int source_row = 0; source_row < m_source.rowCount(); ++source_row )
    m_sections.append( sectionsOf( source_row ) );
  rebuildRows();
  endResetModel();

  if( isAvailable() != was_available )
    emit availableChanged();
  if( m_grouped != was_grouped )
    emit groupedChanged();
  if( sectionTitles() != old_titles )
    emit sectionTitlesChanged();
}

void UserCircleSectionModel::onSourceRowsInserted( const QModelIndex& parent, int first, int last )
{
  if( parent.isValid() )
    return;

  QList<QList<int>> inserted;
  int count = 0;
  for( int source_row = first; source_row <= last; ++source_row )
  {
    inserted.append( sectionsOf( source_row ) );
    count += static_cast<int>( inserted.last().size() );
  }

  const int first_row = firstRowOf( first );
  beginInsertRows( QModelIndex(), first_row, first_row + count - 1 );
  for( int i = 0; i < inserted.size(); ++i )
    m_sections.insert( first + i, inserted.at( i ) );
  rebuildRows();
  endInsertRows();
  regroupIfGroupsCame();
}

void UserCircleSectionModel::onSourceRowsAboutToBeRemoved( const QModelIndex& parent, int first, int last )
{
  if( parent.isValid() )
    return;

  // Announced now, done in onSourceRowsRemoved(): until then our rows still name the source rows being removed.
  const int first_row = firstRowOf( first );
  const int last_row = firstRowOf( last + 1 ) - 1;
  beginRemoveRows( QModelIndex(), first_row, last_row );
}

void UserCircleSectionModel::onSourceRowsRemoved( const QModelIndex& parent, int first, int last )
{
  if( parent.isValid() )
    return;

  m_sections.remove( first, last - first + 1 );
  rebuildRows();
  endRemoveRows();
  regroupIfGroupsCame();
}

void UserCircleSectionModel::onSourceDataChanged( const QModelIndex& top_left, const QModelIndex& bottom_right, const QList<int>& roles )
{
  if( !top_left.isValid() || !bottom_right.isValid() )
    return;

  int first_row = firstRowOf( top_left.row() );
  int unchanged_from = first_row; // the start of the run of rows whose sections stayed, forwarded as one dataChanged()
  for( int source_row = top_left.row(); source_row <= bottom_right.row(); ++source_row )
  {
    const QList<int> sections = sectionsOf( source_row );
    const int old_count = static_cast<int>( m_sections.at( source_row ).size() );
    if( sections == m_sections.at( source_row ) )
    {
      first_row += old_count;
      continue;
    }

    if( first_row > unchanged_from )
      emit dataChanged( index( unchanged_from ), index( first_row - 1 ), roles );

    // Under other circles now: its rows go and come back where they belong.
    beginRemoveRows( QModelIndex(), first_row, first_row + old_count - 1 );
    m_sections[ source_row ].clear();
    rebuildRows();
    endRemoveRows();
    beginInsertRows( QModelIndex(), first_row, first_row + static_cast<int>( sections.size() ) - 1 );
    m_sections[ source_row ] = sections;
    rebuildRows();
    endInsertRows();

    first_row += static_cast<int>( sections.size() );
    unchanged_from = first_row;
  }

  if( first_row > unchanged_from )
    emit dataChanged( index( unchanged_from ), index( first_row - 1 ), roles );
}
