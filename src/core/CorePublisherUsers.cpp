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

#include "CorePublisher.h"
#include "Core.h"
#include "CoreStateUsers.h"
#include "Log.h"
#include "NetworkClassifier.h"

void CorePublisher::trackUsers()
{
  // Each of these names the users whose facts it may change: only theirs
  // are judged again at the turn's end.
  const auto one = [ this ]( VNumber user_id ) { noteUserChanged( user_id ); };
  connect( &m_core, &Core::userConnected, this, one, Qt::DirectConnection );
  connect( &m_core, &Core::userDisconnected, this, one, Qt::DirectConnection );
  connect( &m_core, &Core::userRemoved, this, one, Qt::DirectConnection );
  connect( &m_core, &Core::userRelayHopChanged, this, one, Qt::DirectConnection );
  connect( &m_core, &Core::userSightChanged, this, one, Qt::DirectConnection );
  connect( &m_core, &Core::e2eIdentityKeyChanged, this, one, Qt::DirectConnection );
  connect( &m_core, &Core::userSaveRequested, this, one, Qt::DirectConnection ); // a user minted from a uuid: no other signal names it
  connect( &m_core, &Core::userNotRespondingChanged, this, [ this ]( VNumber user_id, bool ) { noteUserChanged( user_id ); }, Qt::DirectConnection );
  connect( &m_core, &Core::e2eIdentityMismatchDetected, this, [ this ]( VNumber user_id, const QByteArray&, TrustSource ) { noteUserChanged( user_id ); },
           Qt::DirectConnection );
  connect( &m_core, &Core::e2eIdentityUpdateRejected, this, [ this ]( VNumber user_id, TrustSource ) { noteUserChanged( user_id ); }, Qt::DirectConnection );
  connect( &m_core, &Core::nearbyHeard, this, [ this ]( const QUuid&, VNumber user_id ) { noteUserChanged( user_id ); }, Qt::DirectConnection );
  connect( &m_core, &Core::nearbyLost, this, [ this ]( const QUuid&, VNumber user_id ) { noteUserChanged( user_id ); }, Qt::DirectConnection );
  connect( &m_core, &Core::userTransportChanged, this, one, Qt::DirectConnection );
  connect( &m_core, &Core::linkSuggestionChanged, this, one, Qt::DirectConnection );
  connect( &m_core, &Core::meshHeard, this, [ this ]( const QUuid&, VNumber user_id ) { noteUserChanged( user_id ); }, Qt::DirectConnection );
  connect( &m_core, &Core::meshLost, this, [ this ]( const QUuid&, VNumber user_id ) { noteUserChanged( user_id ); }, Qt::DirectConnection );
  connect( &m_core, &Core::userBlockedChanged, this, [ this ]( const QUuid& user_uuid, bool )
  {
    if( m_receive )
      noteUserChanged( m_core.userManager().findUserByUuid( user_uuid ).id() ); // rare: a person's own choice
  }, Qt::DirectConnection );
  // Our own user: what we share and with whom, which every other user's facts read.
  connect( &m_core, &Core::userUpdated, this, [ this ]( VNumber user_id )
  {
    if( user_id == ID_LOCAL_USER )
      markDirty( Domain::Users );
    else
      noteUserChanged( user_id );
  }, Qt::DirectConnection );

  // What no single user names: every user is judged again.
  const auto all = [ this ]() { markDirty( Domain::Users ); };
  connect( &m_core, &Core::savedDataLoaded, this, all, Qt::DirectConnection );
  connect( &m_core, &Core::groupUpdated, this, all, Qt::DirectConnection ); // a co-member of a group of ours is a relay contact
  connect( &m_core, &Core::groupJoined, this, all, Qt::DirectConnection );
  connect( &m_core, &Core::circlesChanged, this, all, Qt::DirectConnection );
  connect( &m_core, &Core::shareModesChanged, this, all, Qt::DirectConnection );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  connect( &m_core, &Core::legacyPeersChanged, this, all, Qt::DirectConnection );
#endif
  connect( &m_core.networkClassifier(), &NetworkClassifier::categoryChanged, this, all, Qt::DirectConnection );
  connect( &m_core.networkClassifier(), &NetworkClassifier::joinedNetworksChanged, this, all, Qt::DirectConnection );

  // The domain's own fields, or nothing of it: no user's facts.
  const auto none = [ this ]() { noteUsersTold(); };
  connect( &m_core, &Core::defaultChatReachChanged, this, none, Qt::DirectConnection );
  connect( &m_core, &Core::hostNotFound, this, none, Qt::DirectConnection );
  connect( &m_core, &Core::manualHostLookedUp, this, none, Qt::DirectConnection );
  connect( &m_core, &Core::manualDialUnanswered, this, none, Qt::DirectConnection );
  connect( &m_core, &Core::manualDialRefused, this, none, Qt::DirectConnection );
}

void CorePublisher::noteUserChanged( VNumber user_id )
{
  if( !m_receive )
    return;

  if( user_id != ID_INVALID )
    m_changedUserIds.add( user_id );
  noteUsersTold();
}

void CorePublisher::noteUsersTold()
{
  if( !m_receive )
    return;

  m_usersTold = true;
  noteDirty( Domain::Users );
}

void CorePublisher::rebuildUsers( CoreState& state, bool whole ) const
{
  // Whole too when the turn's users signals said nothing of what changed:
  // a relayed signal this file does not know of.
  if( whole || !m_usersTold )
  {
    state.m_users = CoreStateUsers::fromCore( m_core );
    return;
  }

  state.m_users = CoreStateUsers::fromCore( m_core, state.m_users, m_changedUserIds );
  if( m_verify )
  {
    const QStringList differences = state.m_users.factsDifferences( CoreStateUsers::fromCore( m_core ) );
    if( !differences.isEmpty() )
      qCWarning( lcCore ) << qPrintable( objectName() ) << "incremental facts differ from a whole rebuild:" << qPrintable( differences.join( QStringLiteral( "; " ) ) );
  }
}
