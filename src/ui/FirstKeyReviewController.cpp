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

#include "FirstKeyReviewController.h"

#include "CoreClient.h"
#include "Log.h"
#include "TextRules.h"
#include "User.h"

#include <algorithm>

FirstKeyReviewController::FirstKeyReviewController( CoreClient& client, QObject* parent )
 : QObject( parent ),
   m_client( client )
{
  setObjectName( QStringLiteral( "FirstKeyReviewController" ) );
  connect( &m_client, &CoreClient::firstKeysToConfirmChanged, this, &FirstKeyReviewController::refresh );
  connect( &m_client, &CoreClient::pictureApplied, this, &FirstKeyReviewController::refresh );
  connect( &m_client, &CoreClient::userUpdated, this, [ this ]( VNumber user_id )
  {
    // A name changed, or a key answered elsewhere (the chat's bar): only a row of ours matters.
    if( std::ranges::any_of( m_keys, [ user_id ]( const FirstKeyToConfirm& key ) { return key.userId == user_id; } ) )
      refresh();
  } );
  refresh();
}

QVariantList FirstKeyReviewController::keys() const
{
  QVariantList rows;
  for( const FirstKeyToConfirm& key : m_keys )
  {
    rows.append( QVariantMap{ { QStringLiteral( "userId" ), QVariant::fromValue( key.userId ) },
                              { QStringLiteral( "name" ), m_names.at( rows.size() ) },
                              { QStringLiteral( "since" ), key.since.toLocalTime() },
                              { QStringLiteral( "fromHost" ), key.fromHost },
                              { QStringLiteral( "overBluetooth" ), key.overBluetooth },
                              { QStringLiteral( "legacyOnline" ), key.legacyOnline },
                              { QStringLiteral( "legacyOnlineFrom" ), key.legacyOnlineFrom },
                              { QStringLiteral( "flagged" ), key.isFlagged() } } );
  }
  return rows;
}

int FirstKeyReviewController::count() const noexcept
{
  return static_cast<int>( m_keys.size() );
}

QString FirstKeyReviewController::firstName() const
{
  return m_names.size() == 1 ? m_names.first() : QString();
}

bool FirstKeyReviewController::allFlagged() const noexcept
{
  return !m_keys.isEmpty() && std::ranges::all_of( m_keys, []( const FirstKeyToConfirm& key ) { return key.isFlagged(); } );
}

void FirstKeyReviewController::confirmKey( VNumber user_id )
{
  qCDebug( lcUi ) << qPrintable( objectName() ) << "the person confirms the first key of user id" << user_id;
  m_client.confirmE2EKeyChange( user_id ); // the row goes with the firstKeysToConfirmChanged() that follows
}

void FirstKeyReviewController::refuseKey( VNumber user_id )
{
  qCDebug( lcUi ) << qPrintable( objectName() ) << "the person says the first key of user id" << user_id << "is not theirs";
  m_client.refuseE2EKeyChange( user_id );
}

void FirstKeyReviewController::confirmAll()
{
  qCDebug( lcUi ) << qPrintable( objectName() ) << "the person confirms every first key not flagged," << m_keys.size() << "waiting";
  m_client.confirmAllFirstKeys();
}

void FirstKeyReviewController::refresh()
{
  m_client.askFirstKeysToConfirm( this, [ this ]( const QList<FirstKeyToConfirm>& keys )
  {
    QStringList names;
    names.reserve( keys.size() );
    for( const FirstKeyToConfirm& key : keys )
      names.append( nameOf( key.userId ) );
    const bool same = keys.size() == m_keys.size() && names == m_names
                      && std::ranges::equal( keys, m_keys, []( const FirstKeyToConfirm& a, const FirstKeyToConfirm& b )
                      {
                        return a.userId == b.userId && a.since == b.since && a.fromHost == b.fromHost && a.overBluetooth == b.overBluetooth
                               && a.legacyOnline == b.legacyOnline && a.legacyOnlineFrom == b.legacyOnlineFrom;
                      } );
    m_keys = keys;
    m_names = names;
    if( !same )
      emit keysChanged();
  } );
}

QString FirstKeyReviewController::nameOf( VNumber user_id ) const
{
  const User user = m_client.state().users().findUser( user_id );
  return TextRules::nameOrFallback( user.profile().displayName(), user.privateUuid() );
}
