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
#include "UserGroupRowsModel.h"

#include "CoreClient.h"
#include "CoreStateUsers.h"
#include "Group.h"
#include "User.h"
#include "UserListModel.h"

#include <algorithm>

UserGroupRowsModel::UserGroupRowsModel( CoreClient& client, QAbstractItemModel& people, QObject* parent )
 : QAbstractListModel( parent ),
   m_client( client )
{
  setObjectName( QStringLiteral( "UserGroupRowsModel" ) );
  m_rows = currentRows();

  connect( &m_client, &CoreClient::groupUpdated, this, &UserGroupRowsModel::refresh );
  connect( &m_client, &CoreClient::groupJoined, this, &UserGroupRowsModel::refresh );
  connect( &m_client, &CoreClient::pictureApplied, this, &UserGroupRowsModel::refresh ); // changes held while drawing stopped
  // A member coming online, going, or reached through a relay changes a row of the people first.
  // **Queued, once the people's change is through**: connected before the list
  // that joins both, this model would hear it first -- that list still in the
  // middle of the people's reset or insertion -- and a row of ours inserted
  // then would be one change nested in another, which a model above it (the
  // circles' sections) cannot follow.
  connect( &people, &QAbstractItemModel::dataChanged, this, &UserGroupRowsModel::refresh, Qt::QueuedConnection );
  connect( &people, &QAbstractItemModel::rowsInserted, this, &UserGroupRowsModel::refresh, Qt::QueuedConnection );
  connect( &people, &QAbstractItemModel::rowsRemoved, this, &UserGroupRowsModel::refresh, Qt::QueuedConnection );
  connect( &people, &QAbstractItemModel::modelReset, this, &UserGroupRowsModel::refresh, Qt::QueuedConnection );
}

int UserGroupRowsModel::rowCount( const QModelIndex& parent ) const
{
  return parent.isValid() ? 0 : static_cast<int>( m_rows.size() );
}

QVariant UserGroupRowsModel::data( const QModelIndex& index, int role ) const
{
  if( !index.isValid() || index.row() < 0 || index.row() >= m_rows.size() )
    return QVariant();

  const Row& row = m_rows.at( index.row() );
  switch( role )
  {
  case UserListModel::UserIdRole:        return QVariant::fromValue( row.id );
  case UserListModel::DisplayNameRole:   return row.name;
  case UserListModel::ColorHexRole:      return row.colorHex;
  case UserListModel::AvatarVersionRole: return row.avatarVersion;
  case UserListModel::IsOnlineRole:
  case UserListModel::IsReachableRole:   return row.online;
  case UserListModel::IsGroupRole:
  case UserListModel::HasOwnNameRole:    return true; // a group always has a name: never sorted with the nameless
  case UserListModel::MemberCountRole:   return row.memberCount;
  case UserListModel::LastConnectionRole: return QVariant();
  case UserListModel::LegacyVersionRole:
  case UserListModel::RelayNameRole:
  case UserListModel::DeviceNameRole:
  case UserListModel::PresenceRole:      return QString();
  default:
    break;
  }
  // Every other role is a person's: a group is none of them (not a contact, a favourite, blocked...). Read at each
  // comparison of the list's sort: the names are built once.
  static const QHash<int, QByteArray> c_roleNames = UserListModel::sharedRoleNames();
  return c_roleNames.contains( role ) ? QVariant( false ) : QVariant();
}

QHash<int, QByteArray> UserGroupRowsModel::roleNames() const
{
  return UserListModel::sharedRoleNames();
}

UserGroupRowsModel::Row UserGroupRowsModel::rowOf( const Group& group ) const
{
  const CoreStateUsers& users = m_client.state().users();
  Row row;
  row.id = group.id();
  row.name = group.name();
  row.colorHex = group.color();
  row.avatarVersion = group.avatarLastModified().isValid() ? group.avatarLastModified().toMSecsSinceEpoch() : qint64( 0 );
  row.memberCount = static_cast<int>( group.usersId().size() );
  row.online = std::ranges::any_of( group.usersId(), [ &users ]( VNumber member_id )
  {
    return member_id != ID_LOCAL_USER
           && ( users.findUser( member_id ).status() == User::Online || users.facts( member_id ).reportedRelayHop != ID_INVALID );
  } );
  return row;
}

QList<UserGroupRowsModel::Row> UserGroupRowsModel::currentRows() const
{
  QList<Row> rows;
  for( const Group& group : m_client.state().users().customGroups() )
    rows.append( rowOf( group ) );
  // By id, the order they were made in: the groups come from a hash, and a stable order keeps a change a change, not a reset.
  std::ranges::sort( rows, {}, &Row::id );
  return rows;
}

void UserGroupRowsModel::refresh()
{
  // Both lists by id: one walk removes the groups gone, inserts those come, and announces the rows changed -- never a
  // reset, which the joined list would pass on to the whole Users list (its scroll, its delegates).
  const QList<Row> rows = currentRows();
  int i = 0;
  for( const Row& fresh : rows )
  {
    while( i < m_rows.size() && m_rows.at( i ).id < fresh.id )
    {
      beginRemoveRows( QModelIndex(), i, i );
      m_rows.removeAt( i );
      endRemoveRows();
    }
    if( i < m_rows.size() && m_rows.at( i ).id == fresh.id )
    {
      if( !( m_rows.at( i ) == fresh ) )
      {
        m_rows[ i ] = fresh;
        emit dataChanged( index( i ), index( i ) );
      }
    }
    else
    {
      beginInsertRows( QModelIndex(), i, i );
      m_rows.insert( i, fresh );
      endInsertRows();
    }
    ++i;
  }
  if( i < m_rows.size() )
  {
    beginRemoveRows( QModelIndex(), i, static_cast<int>( m_rows.size() ) - 1 );
    m_rows.resize( i );
    endRemoveRows();
  }
}
