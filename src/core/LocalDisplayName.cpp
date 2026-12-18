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
#include "LocalDisplayName.h"
#include "LocalIdentity.h"
#include "UserProfile.h"

void LocalDisplayName::setRule( const DisplayNameRule& rule )
{
  m_rule = rule;
}

const DisplayNameRule& LocalDisplayName::rule() const noexcept
{
  return m_rule;
}

bool LocalDisplayName::isLocked() const noexcept
{
  return !m_rule.isChangeAllowed() && !m_rule.accountName().isEmpty();
}

const QString& LocalDisplayName::own() const noexcept
{
  return m_own;
}

const QString& LocalDisplayName::proposed() const noexcept
{
  return m_proposed;
}

bool LocalDisplayName::isChosen() const
{
  if( m_own.isEmpty() )
    return false;
  if( !m_proposed.isEmpty() )
    return m_own != m_proposed;
  return !LocalIdentity::isAccountsOwnName( m_own, m_rule.accountName() );
}

void LocalDisplayName::load( const QString& own_name, const QString& proposed_name )
{
  m_own = own_name;
  m_proposed = proposed_name;
}

void LocalDisplayName::propose( const QString& name )
{
  m_own = name;
  m_proposed = name;
}

QString LocalDisplayName::apply( const UserProfile& profile )
{
  const QString name = m_rule.nameFor( profile );
  if( !isChosen() )
    propose( name.isEmpty() ? m_own : name ); // recorded: what the account gives may change before the next start
  return isLocked() && !name.isEmpty() ? name : m_own;
}

QString LocalDisplayName::change( const UserProfile& profile, const QString& shown_now )
{
  if( isLocked() )
    return apply( profile );
  const QString asked = profile.displayName().isEmpty() ? shown_now : profile.displayName();
  const QString name = m_rule.nameFor( profile );
  if( name.isEmpty() )
    m_own = asked;
  else if( asked == shown_now ? !isChosen() : asked == name )
    propose( name );
  else if( asked != m_own )
  {
    m_proposed = name; // what was proposed when they chose
    m_own = asked;
  }
  return m_own;
}
