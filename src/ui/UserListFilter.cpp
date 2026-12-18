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
#include "UserListFilter.h"
#include "PrefixFilterProxyModel.h"

#include <QSettings>

namespace
{
constexpr auto c_filterKey = "Users/Filter";
} // anonymous namespace

UserListFilter::UserListFilter( QSettings& settings, PrefixFilterProxyModel& proxy, const std::optional<QString>& rc_start, QObject* parent )
 : QObject( parent ),
   m_settings( settings ),
   m_proxy( proxy )
{
  setObjectName( QStringLiteral( "UserListFilter" ) );
  m_pill = pillOf( rc_start.value_or( m_settings.value( QLatin1String( c_filterKey ) ).toString() ) );
  apply();
}

int UserListFilter::pill() const noexcept
{
  return m_pill;
}

void UserListFilter::setPill( int pill )
{
  if( pill < All || pill >= NumPills || pill == m_pill )
    return;

  m_pill = pill;
  if( pill != Blocked )
    m_settings.setValue( QLatin1String( c_filterKey ), wordOf( pill ) );
  apply();
  emit pillChanged();
}

QString UserListFilter::wordOf( int pill )
{
  switch( pill )
  {
  case All: return QStringLiteral( "all" );
  case Contacts: return QStringLiteral( "contacts" );
  case Online: return QStringLiteral( "online" );
  case Favorites: return QStringLiteral( "favorites" );
  case Groups: return QStringLiteral( "groups" );
  default: return QString();
  }
}

int UserListFilter::pillOf( const QString& word )
{
  for( int pill = All; pill < Blocked; ++pill )
  {
    if( word == wordOf( pill ) )
      return pill;
  }
  return All;
}

void UserListFilter::apply()
{
  // UserListModel's own role names, one per pill.
  static const QString c_roles[NumPills]{ QString(), QStringLiteral( "isContact" ), QStringLiteral( "isReachable" ), QStringLiteral( "isFavorite" ),
                                          QStringLiteral( "isGroup" ), QStringLiteral( "isBlocked" ) };
  m_proxy.setRequiredRoleName( c_roles[m_pill] );
  // **A blocked person is listed only under Blocked** (WhatsApp's reading):
  // every other pill, its circle sections, a search and Select all leave
  // them out, so the block reads as "out of my list" -- and they are never
  // lost, the Blocked pill keeping them within Unblock's reach.
  m_proxy.setExcludedRoleName( m_pill == Blocked ? QString() : QStringLiteral( "isBlocked" ) );
}
