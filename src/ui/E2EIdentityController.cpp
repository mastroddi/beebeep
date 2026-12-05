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

#include "E2EIdentityController.h"

#include "CoreClient.h"
#include "Log.h"

namespace
{
constexpr auto c_kindMismatch = "mismatch";
constexpr auto c_kindRejected = "rejected";
constexpr auto c_kindChanged = "changed";
constexpr auto c_kindUnconfirmed = "unconfirmed";
}

E2EIdentityController::E2EIdentityController( CoreClient& client, QObject* parent )
 : QObject( parent ),
   m_client( client )
{
  setObjectName( QStringLiteral( "E2EIdentityController" ) );

  connect( &m_client, &CoreClient::e2eIdentityMismatchDetected, this, [ this ]( VNumber user_id, const QByteArray& new_key, TrustSource source )
  {
    onMismatchDetected( user_id, new_key, static_cast<int>( source ) );
  } );
  connect( &m_client, &CoreClient::e2eIdentityUpdateRejected, this, [ this ]( VNumber user_id, TrustSource source )
  {
    onUpdateRejected( user_id, source == TrustSource::Handshake );
  } );
  connect( &m_client, &CoreClient::e2eIdentityKeyChanged, this, &E2EIdentityController::onKeyChanged );
  connect( &m_client, &CoreClient::userUpdated, this, &E2EIdentityController::onUserUpdated );
  connect( &m_client, &CoreClient::pictureApplied, this, &E2EIdentityController::onPictureApplied );
  connect( &m_client, &CoreClient::userRemoved, this, &E2EIdentityController::onUserRemoved );
  refreshUnconfirmedKeys();
  takePendingMismatches();
}

QVariantMap E2EIdentityController::warningsByUserId() const
{
  QVariantMap warnings;

  for( auto it = m_changedKeys.cbegin(); it != m_changedKeys.cend(); ++it )
    warnings.insert( QString::number( *it ), QVariantMap{ { QStringLiteral( "kind" ), QLatin1String( c_kindChanged ) },
                                                          { QStringLiteral( "inPerson" ), false },
                                                          { QStringLiteral( "presented" ), false } } );

  // Later inserts win for the same contact: a rejection notice outranks a
  // neutral note, and a pending mismatch -- the one still needing a
  // decision -- outranks both.
  for( auto it = m_rejectedUpdates.cbegin(); it != m_rejectedUpdates.cend(); ++it )
    warnings.insert( QString::number( it.key() ), QVariantMap{ { QStringLiteral( "kind" ), QLatin1String( c_kindRejected ) },
                                                               { QStringLiteral( "inPerson" ), false },
                                                               { QStringLiteral( "presented" ), it.value() } } );

  // A change that waits for the person outranks both notes: messages are held until they answer it.
  for( const VNumber user_id : m_unconfirmedKeys )
    warnings.insert( QString::number( user_id ), QVariantMap{ { QStringLiteral( "kind" ), QLatin1String( c_kindUnconfirmed ) },
                                                              { QStringLiteral( "inPerson" ), false },
                                                              { QStringLiteral( "presented" ), false },
                                                              { QStringLiteral( "movedToNew" ), isMovedToNew( user_id ) } } );

  for( auto it = m_pendingMismatches.cbegin(); it != m_pendingMismatches.cend(); ++it )
  {
    // **A radio is a link like any**: another key proved over Bluetooth is
    // someone presenting the identity, as over the network -- never "in
    // person", which only a check two people make together may say.
    const auto source = static_cast<TrustSource>( it.value().source );
    warnings.insert( QString::number( it.key() ), QVariantMap{ { QStringLiteral( "kind" ), QLatin1String( c_kindMismatch ) },
                                                               { QStringLiteral( "inPerson" ), false },
                                                               { QStringLiteral( "presented" ), source == TrustSource::Handshake || source == TrustSource::Bluetooth } } );
  }

  return warnings;
}

void E2EIdentityController::acceptNewKey( VNumber user_id )
{
  const auto it = m_pendingMismatches.constFind( user_id );
  if( it == m_pendingMismatches.cend() )
    return;

  const PendingMismatch pending = it.value();
  m_pendingMismatches.erase( it );

  qCDebug( lcUi ) << qPrintable( objectName() ) << "user accepted the new E2E key for user id" << user_id;
  emit warningsChanged();
  // The user just chose this key themselves: the "key changed" note that
  // acknowledgeE2EIdentityMismatch() raised, among the signals of the turn
  // before this answer, would only repeat it.
  m_client.acknowledgeE2EIdentityMismatch( user_id, pending.newKey, static_cast<TrustSource>( pending.source ), this, [ this, user_id ]()
  {
    if( m_changedKeys.remove( user_id ) )
      emit warningsChanged();
  } );
}

void E2EIdentityController::keepCurrentKey( VNumber user_id )
{
  const auto it = m_pendingMismatches.constFind( user_id );
  if( it == m_pendingMismatches.cend() )
    return;

  m_keptCurrentAgainst[ user_id ].insert( it.value().newKey );
  m_pendingMismatches.erase( it );

  qCDebug( lcUi ) << qPrintable( objectName() ) << "user kept the current E2E key for user id" << user_id << "-- ignoring that new key for this session";
  emit warningsChanged();
}

void E2EIdentityController::dismissNotice( VNumber user_id )
{
  const bool rejection_was_presented = m_rejectedUpdates.value( user_id );
  const bool had_rejection = m_rejectedUpdates.remove( user_id );
  const bool had_change = m_changedKeys.remove( user_id );
  if( !had_rejection && !had_change )
    return;

  if( had_rejection )
    m_dismissedRejections.insert( user_id, m_dismissedRejections.value( user_id ) || rejection_was_presented );
  emit warningsChanged();
}

void E2EIdentityController::confirmKeyChange( VNumber user_id )
{
  if( !m_unconfirmedKeys.contains( user_id ) )
    return;

  qCDebug( lcUi ) << qPrintable( objectName() ) << "user confirmed the new E2E key of user id" << user_id;
  m_changedKeys.remove( user_id ); // the person answered it: the neutral note would only repeat it
  m_client.confirmE2EKeyChange( user_id ); // the bar goes with the userUpdated() that follows
}

void E2EIdentityController::refuseKeyChange( VNumber user_id )
{
  if( !m_unconfirmedKeys.contains( user_id ) || !isMovedToNew( user_id ) )
    return;

  qCDebug( lcUi ) << qPrintable( objectName() ) << "user said the first E2E key of user id" << user_id << "is not theirs";
  m_changedKeys.remove( user_id );
  m_client.refuseE2EKeyChange( user_id ); // the bar goes with the userUpdated() that follows
}

bool E2EIdentityController::isMovedToNew( VNumber user_id ) const
{
  // The state Core::isFirstKeyToConfirm() names, read from what the interface holds.
  const User user = m_client.state().users().findUser( user_id );
  return user.isE2eKeyChangeUnconfirmed() && !user.nativeProofAt().isValid() && m_client.state().users().facts( user_id ).legacy;
}

void E2EIdentityController::refreshUnconfirmedKeys()
{
  QSet<VNumber> unconfirmed;
  for( const User& user : m_client.state().users().remoteUsers() )
  {
    if( user.isE2eKeyChangeUnconfirmed() )
      unconfirmed.insert( user.id() );
  }
  if( unconfirmed == m_unconfirmedKeys )
    return;
  m_unconfirmedKeys = unconfirmed;
  emit warningsChanged();
}

void E2EIdentityController::takePendingMismatches()
{
  for( const User& user : m_client.state().users().remoteUsers() )
  {
    const UserFacts& facts = m_client.state().users().facts( user.id() );
    if( !facts.pendingE2eKey.isEmpty() )
      onMismatchDetected( user.id(), facts.pendingE2eKey, static_cast<int>( facts.pendingE2eKeySource ) );
  }
}

void E2EIdentityController::onMismatchDetected( VNumber user_id, const QByteArray& new_key, int source )
{
  if( m_keptCurrentAgainst.value( user_id ).contains( new_key ) )
    return;

  const auto it = m_pendingMismatches.constFind( user_id );
  if( it != m_pendingMismatches.cend() && it.value().newKey == new_key && it.value().source == source )
    return; // the same report again, typically the next reconnect

  m_pendingMismatches.insert( user_id, PendingMismatch{ new_key, source } );
  emit warningsChanged();
}

void E2EIdentityController::onUpdateRejected( VNumber user_id, bool presented )
{
  // A closed notice stays closed for the session -- unless this one is
  // stronger than what was closed: someone presenting the identity after
  // only a report was dismissed.
  const auto dismissed = m_dismissedRejections.constFind( user_id );
  if( dismissed != m_dismissedRejections.cend() && ( dismissed.value() || !presented ) )
    return;

  // A presented key outranks a report: the stronger text wins, never the reverse.
  const auto it = m_rejectedUpdates.constFind( user_id );
  if( it != m_rejectedUpdates.cend() && ( it.value() || !presented ) )
    return;

  m_rejectedUpdates.insert( user_id, presented );
  emit warningsChanged();
}

void E2EIdentityController::onKeyChanged( VNumber user_id )
{
  if( m_changedKeys.contains( user_id ) )
    return;

  m_changedKeys.insert( user_id );
  emit warningsChanged();
}

void E2EIdentityController::onUserUpdated( VNumber user_id )
{
  refreshUnconfirmedKeys();

  // The pending key may have been pinned some other way meanwhile (e.g. an
  // in-person exchange of that same key): nothing is left to decide.
  const auto it = m_pendingMismatches.constFind( user_id );
  if( it == m_pendingMismatches.cend() )
    return;

  if( m_client.state().users().findUser( user_id ).e2ePublicKey() != it.value().newKey )
    return;

  m_pendingMismatches.erase( it );
  emit warningsChanged();
}

void E2EIdentityController::onPictureApplied()
{
  refreshUnconfirmedKeys();
  takePendingMismatches();

  // The profile signals of the hold were dropped: every pending key is checked once, one notice for all.
  bool resolved = false;
  for( auto it = m_pendingMismatches.begin(); it != m_pendingMismatches.end(); )
  {
    if( m_client.state().users().findUser( it.key() ).e2ePublicKey() == it.value().newKey )
    {
      it = m_pendingMismatches.erase( it );
      resolved = true;
    }
    else
      ++it;
  }
  if( resolved )
    emit warningsChanged();
}

void E2EIdentityController::onUserRemoved( VNumber user_id )
{
  const bool had_mismatch = m_pendingMismatches.remove( user_id );
  const bool had_rejection = m_rejectedUpdates.remove( user_id );
  const bool had_change = m_changedKeys.remove( user_id );
  const bool had_unconfirmed = m_unconfirmedKeys.remove( user_id );
  const bool had_warning = had_mismatch || had_rejection || had_change || had_unconfirmed;
  m_keptCurrentAgainst.remove( user_id );
  m_dismissedRejections.remove( user_id );

  if( had_warning )
    emit warningsChanged();
}
