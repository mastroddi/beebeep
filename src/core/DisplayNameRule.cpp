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
#include "DisplayNameRule.h"
#include "TextRules.h"
#include "UserProfile.h"

#include <QStringList>

namespace
{

/** @brief A name as the system or the profile writes it, its spaces single, cut at a whole word where it is longer than a name may be. */
QString cleaned( const QString& name )
{
  return TextRules::cleanNameToWholeWords( name );
}

}

DisplayNameRule::DisplayNameRule( Source source, Order order, bool order_set ) noexcept
 : m_source( source ),
   m_order( order ),
   m_orderSet( order_set )
{
}

DisplayNameRule::Source DisplayNameRule::source() const noexcept
{
  return m_source;
}

DisplayNameRule::Order DisplayNameRule::order() const noexcept
{
  return m_order;
}

bool DisplayNameRule::isOrderSet() const noexcept
{
  return m_orderSet;
}

bool DisplayNameRule::isChangeAllowed() const noexcept
{
  return m_changeAllowed;
}

void DisplayNameRule::setChangeAllowed( bool allowed ) noexcept
{
  m_changeAllowed = allowed;
}

const QString& DisplayNameRule::accountName() const noexcept
{
  return m_accountName;
}

void DisplayNameRule::setAccountName( const QString& account_name )
{
  m_accountName = cleaned( account_name );
}

bool DisplayNameRule::asksDirectory() const noexcept
{
  return m_source == Source::Directory || ( m_source == Source::Smart && m_inVerifiedDomain );
}

void DisplayNameRule::setInVerifiedDomain( bool in_verified_domain ) noexcept
{
  m_inVerifiedDomain = in_verified_domain;
}

void DisplayNameRule::takeDirectoryNames( const DirectoryNames& names )
{
  m_directoryAnswered = true;
  m_directoryNames = names;
}

QString DisplayNameRule::directoryName() const
{
  if( !asksDirectory() )
    return QString();
  const QString display_name = cleaned( m_directoryNames.displayName );
  if( !display_name.isEmpty() || m_source == Source::Directory )
    return display_name;
  return cleaned( m_directoryNames.givenName + QLatin1Char( ' ' ) + m_directoryNames.surname );
}

void DisplayNameRule::setLastDirectoryName( const QString& directory_name )
{
  m_lastDirectoryName = cleaned( directory_name );
}

QString DisplayNameRule::sourceName( const UserProfile& profile ) const
{
  switch( m_source )
  {
  case Source::Smart:
  case Source::Directory:
    return directoryName();
  case Source::Account:
    return m_accountName;
  case Source::FullName:
  {
    const QString first = profile.firstName().trimmed();
    const QString last = profile.lastName().trimmed();
    return cleaned( ( m_order == Order::LastFirst ? QStringList{ last, first } : QStringList{ first, last } ).join( QLatin1Char( ' ' ) ) );
  }
  }
  return QString();
}

QString DisplayNameRule::nameFor( const UserProfile& profile ) const
{
  const QString name = sourceName( profile );
  if( !name.isEmpty() )
    return name;
  if( !asksDirectory() )
    return m_source == Source::Smart ? QString() : m_accountName;
  if( !m_lastDirectoryName.isEmpty() )
    return m_lastDirectoryName;
  return m_source == Source::Directory && m_directoryAnswered ? m_accountName : QString();
}

QString DisplayNameRule::fallbackReason( const UserProfile& profile ) const
{
  if( !sourceName( profile ).isEmpty() || ( m_source == Source::Smart && !asksDirectory() ) )
    return QString();
  const QString missing = asksDirectory() && !m_directoryAnswered ? QStringLiteral( "the domain has not answered yet" )
                          : asksDirectory()                       ? QStringLiteral( "the domain gives no name" )
                          : m_source == Source::FullName          ? QStringLiteral( "no first or last name yet" )
                                                                  : QStringLiteral( "the system gives no account name" );
  const QString used = nameFor( profile );
  if( used.isEmpty() )
    return missing + QStringLiteral( ": the name stays as it is" );
  return missing + ( asksDirectory() && used == m_lastDirectoryName ? QStringLiteral( ": the last one it gave is used" ) : QStringLiteral( ": the account's name is used" ) );
}

QString DisplayNameRule::sourceWord( Source source )
{
  switch( source )
  {
  case Source::FullName:
    return QStringLiteral( "fullname" );
  case Source::Directory:
    return QStringLiteral( "directory" );
  case Source::Account:
    return QStringLiteral( "account" );
  case Source::Smart:
    break;
  }
  return QStringLiteral( "smart" );
}

QString DisplayNameRule::orderWord( Order order )
{
  return order == Order::LastFirst ? QStringLiteral( "lastFirst" ) : QStringLiteral( "firstLast" );
}
