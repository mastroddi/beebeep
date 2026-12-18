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

#include "UserSelection.h"
#include "CoreClient.h"
#include "Log.h"
#include "UserListModel.h"
#include "UserSelectionAction.h"

#include <QAbstractItemModel>
#include <QGuiApplication>
#include <QLocale>

namespace
{
constexpr int c_namesShownWhole = 3;
constexpr auto c_userIdRole = "userId";
constexpr auto c_displayNameRole = "displayName";
} // anonymous namespace

UserSelection::UserSelection( UserListModel& users, QAbstractItemModel& shown, CoreClient& client, QObject* parent )
 : QObject( parent ),
   m_users( users ),
   m_shown( shown ),
   m_client( client )
{
  setObjectName( QStringLiteral( "UserSelection" ) );
  connect( &m_users, &QAbstractItemModel::dataChanged, this, &UserSelection::prune );
  connect( &m_users, &QAbstractItemModel::rowsRemoved, this, &UserSelection::prune );
  connect( &m_users, &QAbstractItemModel::modelReset, this, &UserSelection::prune );
}

bool UserSelection::isActive() const noexcept
{
  return m_active;
}

int UserSelection::count() const noexcept
{
  return static_cast<int>( m_ids.size() );
}

int UserSelection::revision() const noexcept
{
  return m_revision;
}

bool UserSelection::isBlockedList() const noexcept
{
  return m_blockedList;
}

void UserSelection::setBlockedList( bool blocked_list )
{
  if( blocked_list == m_blockedList )
    return;
  m_blockedList = blocked_list;
  end();
  emit blockedListChanged();
}

void UserSelection::start( VNumber user_id )
{
  const bool ticked = user_id != ID_INVALID && isSelectable( user_id ) && tick( user_id );
  if( ticked )
    m_anchor = user_id;
  if( !m_active )
  {
    m_active = true;
    qCDebug( lcUi ) << qPrintable( objectName() ) << "starts";
    emit activeChanged();
  }
  if( ticked )
    announce();
}

void UserSelection::end()
{
  const bool had_ids = !m_ids.isEmpty();
  m_ids.clear();
  m_anchor = ID_INVALID;
  if( m_active )
  {
    m_active = false;
    qCDebug( lcUi ) << qPrintable( objectName() ) << "ends";
    emit activeChanged();
  }
  if( had_ids )
    announce();
}

bool UserSelection::contains( VNumber user_id ) const
{
  return m_ids.contains( user_id );
}

bool UserSelection::isSelectable( VNumber user_id ) const
{
  const QVariantMap facts = m_users.userAsMap( user_id );
  return !facts.isEmpty() && facts.value( QStringLiteral( "isBlocked" ) ).toBool() == m_blockedList;
}

void UserSelection::toggle( VNumber user_id )
{
  if( !isSelectable( user_id ) )
    return;
  if( !m_active )
  {
    start( user_id );
    return;
  }
  if( !m_ids.removeOne( user_id ) )
    m_ids.append( user_id );
  m_anchor = user_id;
  announce();
}

void UserSelection::extendTo( VNumber user_id )
{
  const int from = m_anchor == ID_INVALID ? -1 : shownRowOf( m_anchor );
  const int to = shownRowOf( user_id );
  if( from < 0 || to < 0 || !m_active )
  {
    toggle( user_id );
    return;
  }
  bool added = false;
  for( int row = std::min( from, to ); row <= std::max( from, to ); ++row )
  {
    const VNumber id = shownIdAt( row );
    if( isSelectable( id ) )
      added = tick( id ) || added;
  }
  if( added )
    announce();
}

bool UserSelection::click( VNumber user_id )
{
  const Qt::KeyboardModifiers modifiers = QGuiApplication::keyboardModifiers();
  if( modifiers.testFlag( Qt::ShiftModifier ) )
    extendTo( user_id );
  else if( modifiers.testFlag( Qt::ControlModifier ) || m_active )
    toggle( user_id );
  else
    return false;
  return true;
}

void UserSelection::selectShown()
{
  if( !m_active )
    start();
  bool added = false;
  for( int row = 0; row < m_shown.rowCount(); ++row )
  {
    const VNumber id = shownIdAt( row );
    if( isSelectable( id ) )
      added = tick( id ) || added;
  }
  if( added )
    announce();
}

void UserSelection::selectNamed( const QStringList& names )
{
  end();
  start();
  const int name_role = m_shown.roleNames().key( QByteArray( c_displayNameRole ), -1 );
  for( int row = 0; row < m_shown.rowCount() && name_role >= 0; ++row )
  {
    const VNumber id = shownIdAt( row );
    if( names.contains( m_shown.index( row, 0 ).data( name_role ).toString() ) && isSelectable( id ) )
      tick( id );
  }
  announce();
}

int UserSelection::applicableCount( int action ) const
{
  return plan( action ).value( QStringLiteral( "count" ) ).toInt();
}

QString UserSelection::disabledReason( int action ) const
{
  if( m_ids.isEmpty() || applicableCount( action ) > 0 )
    return {};
  switch( action )
  {
  case UserSelectionAction::AddToContacts:
    //: The disabled "Add to contacts" of the Users list's selection, why.
    return tr( "None of them can be added: they are already your contacts" );
  case UserSelectionAction::RemoveFromContacts:
    //: The disabled "Remove from contacts" of the Users list's selection, why.
    return tr( "None of them is your contact" );
  default:
    return {};
  }
}

QVariantMap UserSelection::plan( int action ) const
{
  QVariantList ids;
  QStringList names;
  QStringList already_contacts;
  QStringList to_verify;
  QStringList not_contacts;
  for( const VNumber id : m_ids )
  {
    const QVariantMap facts = m_users.userAsMap( id );
    if( facts.isEmpty() )
      continue;
    const QString name = facts.value( QStringLiteral( "displayName" ) ).toString();
    const auto verdict = UserSelectionAction::verdictOf( action, facts.value( QStringLiteral( "isContact" ) ).toBool(),
                                                         facts.value( QStringLiteral( "contactSuspended" ) ).toBool(),
                                                         facts.value( QStringLiteral( "isBlocked" ) ).toBool() );
    switch( verdict )
    {
    case UserSelectionAction::Applies:
      ids.append( QVariant::fromValue( id ) );
      names.append( name );
      break;
    case UserSelectionAction::AlreadyContact: already_contacts.append( name ); break;
    case UserSelectionAction::ToVerify: to_verify.append( name ); break;
    case UserSelectionAction::NotContact: not_contacts.append( name ); break;
    default: break; // the other world's: never ticked here (setBlockedList(), prune())
    }
  }
  QStringList skipped;
  if( !already_contacts.isEmpty() )
    //: In the confirmation of adding the selected people to the contacts: those skipped. %1: their names.
    skipped.append( tr( "Not added, already your contacts: %1" ).arg( shortNames( already_contacts ) ) );
  if( !to_verify.isEmpty() )
    //: In the confirmation of adding the selected people to the contacts: contacts whose security key changed, skipped. %1: their names.
    skipped.append( tr( "Not added, to verify first in their details: %1" ).arg( shortNames( to_verify ) ) );
  if( !not_contacts.isEmpty() )
    //: In the confirmation of removing the selected people from the contacts: those skipped. %1: their names.
    skipped.append( tr( "Not removed, not your contacts: %1" ).arg( shortNames( not_contacts ) ) );
  return { { QStringLiteral( "userIds" ), ids },
           { QStringLiteral( "count" ), static_cast<int>( ids.size() ) },
           { QStringLiteral( "names" ), shortNames( names ) },
           { QStringLiteral( "skipped" ), skipped } };
}

void UserSelection::apply( int action, const QVariantList& user_ids )
{
  int done = 0;
  for( const QVariant& value : user_ids )
  {
    const VNumber id = value.value<VNumber>();
    const QVariantMap facts = m_users.userAsMap( id );
    if( facts.isEmpty() )
      continue;
    const auto verdict = UserSelectionAction::verdictOf( action, facts.value( QStringLiteral( "isContact" ) ).toBool(),
                                                         facts.value( QStringLiteral( "contactSuspended" ) ).toBool(),
                                                         facts.value( QStringLiteral( "isBlocked" ) ).toBool() );
    if( verdict != UserSelectionAction::Applies )
      continue;
    if( action == UserSelectionAction::Unblock )
      m_client.unblockUser( id );
    else
      m_users.setContact( id, action == UserSelectionAction::AddToContacts );
    ++done;
  }
  qCDebug( lcUi ) << qPrintable( objectName() ) << "does action" << action << "for" << done << "of" << user_ids.size();
  end();
}

QString UserSelection::shortNames( const QStringList& names )
{
  if( names.size() <= c_namesShownWhole )
    return QLocale().createSeparatedList( names );
  //: Names cut short in a confirmation: "Luca, Laura and 4 others". %1 and %2: the first two names; %n: how many more (at least 2).
  return tr( "%1, %2 and %n other(s)", "", static_cast<int>( names.size() ) - 2 ).arg( names.at( 0 ), names.at( 1 ) );
}

void UserSelection::prune()
{
  const auto before = m_ids.size();
  m_ids.removeIf( [ this ]( VNumber id ) { return !isSelectable( id ); } );
  if( m_anchor != ID_INVALID && !isSelectable( m_anchor ) )
    m_anchor = ID_INVALID;
  // Kept or not, a fact of someone ticked may have changed: what each action applies to is read again.
  if( m_ids.size() != before || !m_ids.isEmpty() )
    announce();
}

VNumber UserSelection::shownIdAt( int row ) const
{
  const int role = m_shown.roleNames().key( QByteArray( c_userIdRole ), -1 );
  return role < 0 ? ID_INVALID : m_shown.index( row, 0 ).data( role ).value<VNumber>();
}

int UserSelection::shownRowOf( VNumber user_id ) const
{
  for( int row = 0; row < m_shown.rowCount(); ++row )
  {
    if( shownIdAt( row ) == user_id )
      return row;
  }
  return -1;
}

bool UserSelection::tick( VNumber user_id )
{
  if( m_ids.contains( user_id ) )
    return false;
  m_ids.append( user_id );
  return true;
}

void UserSelection::announce()
{
  ++m_revision;
  emit changed();
}
