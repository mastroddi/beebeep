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


#include "ManualConnectController.h"
#include "CoreClient.h"
#include "HostEndpoint.h"

ManualConnectController::ManualConnectController( CoreClient& client, QObject* parent )
 : QObject( parent ),
   m_client( client )
{
  setObjectName( "ManualConnectController" );
  connect( &m_client, &CoreClient::manualHostLookedUp, this, &ManualConnectController::onManualHostLookedUp );
  connect( &m_client, &CoreClient::hostNotFound, this, &ManualConnectController::onHostNotFound );
  connect( &m_client, &CoreClient::manualDialUnanswered, this, &ManualConnectController::onManualDialUnanswered );
  connect( &m_client, &CoreClient::manualDialRefused, this, &ManualConnectController::onManualDialRefused );
  connect( &m_client, &CoreClient::userConnected, this, &ManualConnectController::onUserConnected );
  // Who is reached through which relay moves with any user's links: the target is asked again.
  connect( &m_client, &CoreClient::userConnected, this, &ManualConnectController::refreshDialTarget );
  connect( &m_client, &CoreClient::userDisconnected, this, &ManualConnectController::refreshDialTarget );
  connect( &m_client, &CoreClient::userUpdated, this, &ManualConnectController::refreshDialTarget );
  connect( &m_client, &CoreClient::userRelayHopChanged, this, &ManualConnectController::refreshDialTarget );
  // After a hold the presence signals were dropped: the target's state, and its relay, read again.
  connect( &m_client, &CoreClient::pictureApplied, this, [ this ]( const CoreState& )
  {
    onUserConnected();
    refreshDialTarget();
  } );
}

QString ManualConnectController::state() const
{
  switch( m_state )
  {
  case State::Idle:       return QStringLiteral( "idle" );
  case State::LookingUp:  return QStringLiteral( "lookingUp" );
  case State::Connecting: return QStringLiteral( "connecting" );
  case State::NoAnswer:   return QStringLiteral( "noAnswer" );
  case State::NotFound:   return QStringLiteral( "notFound" );
  case State::NotAllowed: return QStringLiteral( "notAllowed" );
  case State::Connected:  return QStringLiteral( "connected" );
  }
  return QStringLiteral( "idle" );
}

const QString& ManualConnectController::host() const noexcept
{
  return m_host;
}

QString ManualConnectController::address() const
{
  return m_target.isHostAddressValid() ? m_target.toString() : QString();
}

bool ManualConnectController::isTargetOnOwnNetwork() const
{
  return m_target.isHostAddressValid() && m_dialTarget.onOwnNetwork;
}

QString ManualConnectController::relayName() const
{
  const VNumber relayed_id = relayedTarget();
  if( relayed_id == ID_INVALID )
    return {};
  const User hop = users().findUser( m_dialTarget.relayHopId );
  return hop.profile().displayName(); // a relay talks to us directly: its profile came with the link
}

QString ManualConnectController::relayedName() const
{
  const VNumber relayed_id = relayedTarget();
  if( relayed_id == ID_INVALID )
    return {};
  // Known only from gossip, a peer has a stand-in name ("Bee-123456") until
  // its profile arrives: its address says more until then.
  const User relayed = users().findUser( relayed_id ); // by value: findUser() returns a copy
  const UserProfile& profile = relayed.profile();
  return profile.lastModified().isValid() && !profile.displayName().isEmpty() ? profile.displayName() : m_target.hostAddress().toString();
}

VNumber ManualConnectController::relayedTarget() const
{
  if( !m_target.isHostAddressValid() )
    return ID_INVALID;
  return m_dialTarget.relayedUserId;
}

bool ManualConnectController::isValid( const QString& host, int port ) const
{
  bool parsed = false;
  const HostEndpoint endpoint = HostEndpoint::fromString( host, &parsed );
  return parsed && ( endpoint.port != 0 || ( port > 0 && port <= 65535 ) );
}

QVariantMap ManualConnectController::splitPort( const QString& text ) const
{
  bool parsed = false;
  const HostEndpoint endpoint = HostEndpoint::fromString( text, &parsed );
  if( !parsed || endpoint.port == 0 )
    return QVariantMap();
  return QVariantMap{ { QStringLiteral( "host" ), endpoint.host }, { QStringLiteral( "port" ), static_cast<int>( endpoint.port ) } };
}

QString ManualConnectController::connectTo( const QString& host, int port )
{
  if( !isValid( host, port ) )
    return QStringLiteral( "invalidAddress" ); // spelled as neither an address nor a host name -- whether a name exists is the lookup's to say

  HostEndpoint endpoint = HostEndpoint::fromString( host );
  if( endpoint.port == 0 )
    endpoint.port = static_cast<quint16>( port );

  const quint64 dial = ++m_dial;
  m_client.connectToHost( endpoint, this, [ this, endpoint, dial ]( bool started )
  {
    if( dial != m_dial )
      return; // reset, or another dial asked for since
    if( !started )
    {
      emit dialRefused( QStringLiteral( "networkNotStarted" ) );
      return;
    }
    m_host = endpoint.host;
    m_target = NetworkAddress();
    m_dialTarget = ManualDialTarget();
    if( endpoint.isLiteralAddress() )
      followTarget( NetworkAddress( QHostAddress( endpoint.host ), endpoint.port ) );
    else
      setState( State::LookingUp );
  } );
  return QString();
}

void ManualConnectController::reset()
{
  ++m_dial;
  m_host.clear();
  m_target = NetworkAddress();
  m_dialTarget = ManualDialTarget();
  setState( State::Idle );
}

void ManualConnectController::onManualHostLookedUp( const QString& host_name, const NetworkAddress& network_address )
{
  if( m_state != State::LookingUp || host_name.compare( m_host, Qt::CaseInsensitive ) != 0 )
    return; // another dial's, or one the person has stopped following
  followTarget( network_address );
}

void ManualConnectController::onHostNotFound( const QString& host_name )
{
  if( m_state == State::LookingUp && host_name.compare( m_host, Qt::CaseInsensitive ) == 0 )
    setState( State::NotFound );
}

void ManualConnectController::onManualDialUnanswered( const NetworkAddress& network_address )
{
  if( m_state == State::Connecting && network_address == m_target )
    setState( State::NoAnswer );
}

void ManualConnectController::onManualDialRefused( const NetworkAddress& network_address )
{
  if( m_state == State::Connecting && network_address == m_target )
    setState( State::NotAllowed );
}

void ManualConnectController::onUserConnected()
{
  if( ( m_state == State::Connecting || m_state == State::NoAnswer ) && isTargetOnline() )
    setState( State::Connected );
}

void ManualConnectController::followTarget( const NetworkAddress& network_address )
{
  m_target = network_address;
  m_state = isTargetOnline() ? State::Connected : State::Connecting;
  emit stateChanged(); // always: the address is new even when the state is not
  refreshDialTarget();
}

void ManualConnectController::refreshDialTarget()
{
  if( !m_target.isHostAddressValid() )
    return;
  const NetworkAddress target = m_target;
  m_client.askManualDialTarget( target.hostAddress(), this, [ this, target ]( ManualDialTarget answer )
  {
    if( m_target != target || answer == m_dialTarget )
      return; // another address followed since, or nothing new
    m_dialTarget = answer;
    emit stateChanged();
  } );
}

const CoreStateUsers& ManualConnectController::users() const
{
  return m_client.state().users();
}

bool ManualConnectController::isTargetOnline() const
{
  // By host alone: the peer may have dialed us back (our Announce went with
  // the dial), and an inbound link reports the peer's own listening port.
  const QHostAddress target_host = m_target.hostAddress();
  for( const User& user : users().remoteUsers() )
  {
    if( user.status() == User::Online && user.networkAddress().hostAddress() == target_host )
      return true;
  }
  return false;
}

void ManualConnectController::setState( State state )
{
  if( m_state == state )
    return;
  m_state = state;
  emit stateChanged();
  refreshDialTarget();
}
