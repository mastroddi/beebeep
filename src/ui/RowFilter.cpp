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
#include "RowFilter.h"

#include <QAbstractItemModel>
#include <QByteArray>
#include <QHash>

namespace
{

/** @brief The role of @p role_names named @p role_name, or -1. */
[[nodiscard]] int roleNamed( const QHash<int, QByteArray>& role_names, const QString& role_name )
{
  if( role_name.isEmpty() )
    return -1;
  const QByteArray wanted = role_name.toUtf8();
  for( auto it = role_names.constBegin(); it != role_names.constEnd(); ++it )
  {
    if( it.value() == wanted )
      return it.key();
  }
  return -1;
}

} // namespace

QString RowFilter::filterRoleName() const noexcept
{
  return m_filterRoleName;
}

bool RowFilter::setFilterRoleName( const QString& role_name )
{
  if( m_filterRoleName == role_name )
    return false;
  m_filterRoleName = role_name;
  forgetRoles();
  return true;
}

QString RowFilter::alsoFilterRoleName() const noexcept
{
  return m_alsoFilterRoleName;
}

bool RowFilter::setAlsoFilterRoleName( const QString& role_name )
{
  if( m_alsoFilterRoleName == role_name )
    return false;
  m_alsoFilterRoleName = role_name;
  forgetRoles();
  return true;
}

QString RowFilter::filterPrefix() const noexcept
{
  return m_filterPrefix;
}

bool RowFilter::setFilterPrefix( const QString& prefix )
{
  const QString trimmed_prefix = prefix.trimmed();
  if( m_filterPrefix == trimmed_prefix )
    return false;
  m_filterPrefix = trimmed_prefix;
  m_search = NameSearch( trimmed_prefix );
  return true;
}

bool RowFilter::matches( QStringView text ) const
{
  return m_search.matches( text );
}

QString RowFilter::requiredRoleName() const noexcept
{
  return m_requiredRoleName;
}

bool RowFilter::setRequiredRoleName( const QString& role_name )
{
  if( m_requiredRoleName == role_name )
    return false;
  m_requiredRoleName = role_name;
  forgetRoles();
  return true;
}

QString RowFilter::excludedRoleName() const noexcept
{
  return m_excludedRoleName;
}

bool RowFilter::setExcludedRoleName( const QString& role_name )
{
  if( m_excludedRoleName == role_name )
    return false;
  m_excludedRoleName = role_name;
  forgetRoles();
  return true;
}

QString RowFilter::asideRoleName() const noexcept
{
  return m_asideRoleName;
}

bool RowFilter::setAsideRoleName( const QString& role_name )
{
  if( m_asideRoleName == role_name )
    return false;
  m_asideRoleName = role_name;
  forgetRoles();
  return true;
}

void RowFilter::forgetRoles() noexcept
{
  mp_resolvedFor = nullptr;
}

bool RowFilter::accepts( const QAbstractItemModel& source, int source_row ) const
{
  resolveRoles( source );
  const QModelIndex index = source.index( source_row, 0 );

  if( m_requiredRole != -1 && !source.data( index, m_requiredRole ).toBool() )
    return false;
  if( m_excludedRole != -1 && source.data( index, m_excludedRole ).toBool() )
    return false;
  if( m_asideRole != -1 && m_filterPrefix.isEmpty() && source.data( index, m_asideRole ).toBool() )
    return false;
  if( m_filterPrefix.isEmpty() || m_filterRole == -1 )
    return true;

  const auto found_in = [ this, &source, &index ]( int role ) { return m_search.matches( source.data( index, role ).toString() ); };
  return found_in( m_filterRole ) || ( m_alsoFilterRole != -1 && found_in( m_alsoFilterRole ) );
}

bool RowFilter::readsAnyOf( const QAbstractItemModel& source, const QList<int>& roles ) const
{
  if( roles.isEmpty() )
    return true;
  resolveRoles( source );
  return ( m_requiredRole != -1 && roles.contains( m_requiredRole ) ) || ( m_excludedRole != -1 && roles.contains( m_excludedRole ) )
         || ( m_asideRole != -1 && roles.contains( m_asideRole ) )
         || ( m_filterRole != -1 && !m_filterPrefix.isEmpty() && roles.contains( m_filterRole ) );
}

void RowFilter::resolveRoles( const QAbstractItemModel& source ) const
{
  if( mp_resolvedFor == &source )
    return;
  const QHash<int, QByteArray> role_names = source.roleNames();
  m_filterRole = roleNamed( role_names, m_filterRoleName );
  m_alsoFilterRole = roleNamed( role_names, m_alsoFilterRoleName );
  m_requiredRole = roleNamed( role_names, m_requiredRoleName );
  m_excludedRole = roleNamed( role_names, m_excludedRoleName );
  m_asideRole = roleNamed( role_names, m_asideRoleName );
  mp_resolvedFor = &source;
}
