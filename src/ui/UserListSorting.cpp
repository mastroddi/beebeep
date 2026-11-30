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
constexpr auto c_sortByNameKey = "Users/SortByName";
}

UserListSorting::UserListSorting( QSettings& settings, PrefixFilterProxyModel& proxy, QObject* parent )
 : QObject( parent ),
   m_settings( settings ),
   m_proxy( proxy )
{
  setObjectName( QStringLiteral( "UserListSorting" ) );
  m_byName = m_settings.value( QLatin1String( c_sortByNameKey ), false ).toBool();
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
  m_settings.setValue( QLatin1String( c_sortByNameKey ), by_name );
  apply();
  emit byNameChanged();
}

QStringList UserListSorting::byReachRoleNames()
{
  // UserListModel's own role names.
  return { QStringLiteral( "isOnline" ), QStringLiteral( "isReachedThroughRelay" ), QStringLiteral( "isFavorite" ), QStringLiteral( "displayName" ) };
}

void UserListSorting::apply()
{
  if( m_byName )
    m_proxy.setSortRoleNames( { QStringLiteral( "displayName" ) } );
  else
    m_proxy.setSortRoleNames( byReachRoleNames() );
}
