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

#include "UserListSorting.h"
#include "PrefixFilterProxyModel.h"

#include <QSettings>

namespace
{
constexpr auto c_sortKey = "Users/Sort";
constexpr auto c_byName = "byName";
constexpr auto c_byReach = "byReach";
constexpr auto c_groupsFirstKey = "Users/GroupsFirst";
}

UserListSorting::UserListSorting( QSettings& settings, PrefixFilterProxyModel& proxy, const std::optional<QString>& rc_start, QObject* parent )
 : QObject( parent ),
   m_settings( settings ),
   m_proxy( proxy )
{
  setObjectName( QStringLiteral( "UserListSorting" ) );
  const QString word = rc_start.value_or( m_settings.value( QLatin1String( c_sortKey ) ).toString() );
  m_byName = word == QLatin1String( c_byName ); // another word, or none: by reach, the default
  m_groupsFirst = m_settings.value( QLatin1String( c_groupsFirstKey ), true ).toBool();
  apply();
}

bool UserListSorting::isByName() const noexcept
{
  return m_byName;
}

void UserListSorting::setByName( bool by_name )
{
  if( m_byName == by_name )
    return;

  m_byName = by_name;
  m_settings.setValue( QLatin1String( c_sortKey ), QLatin1String( by_name ? c_byName : c_byReach ) );
  apply();
  emit byNameChanged();
}

bool UserListSorting::isGroupsFirst() const noexcept
{
  return m_groupsFirst;
}

void UserListSorting::setGroupsFirst( bool groups_first )
{
  if( m_groupsFirst == groups_first )
    return;

  m_groupsFirst = groups_first;
  m_settings.setValue( QLatin1String( c_groupsFirstKey ), groups_first );
  apply();
  emit groupsFirstChanged();
}

QStringList UserListSorting::byReachRoleNames()
{
  // UserListModel's own role names. Who has no name of their own ("Bee-123456") after everyone named, whatever the reach.
  return { QStringLiteral( "hasOwnName" ), QStringLiteral( "isOnline" ), QStringLiteral( "isReachedThroughRelay" ), QStringLiteral( "isFavorite" ), QStringLiteral( "isContact" ), QStringLiteral( "displayName" ) };
}

void UserListSorting::apply()
{
  QStringList roles = m_byName ? QStringList{ QStringLiteral( "hasOwnName" ), QStringLiteral( "displayName" ) } : byReachRoleNames();
  if( m_groupsFirst )
    roles.prepend( QStringLiteral( "isGroup" ) ); // UserListModel's and UserGroupRowsModel's role: true first
  m_proxy.setSortRoleNames( roles );
}
