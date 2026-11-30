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

#include "Core.h"
#include "ConnectionTestReplyPayload.h"
#include "ConnectionTestRequestPayload.h"
#include "Log.h"
#include "LogText.h"
#include "NetworkDefaults.h"

#include <QNetworkInterface>

namespace
{

/** @brief address with an IPv4-mapped IPv6 form folded to IPv4, as links and interfaces compare it. */
QHostAddress folded( const QHostAddress& address )
{
  bool is_ipv4 = false;
  const quint32 ipv4 = address.toIPv4Address( &is_ipv4 );
  return is_ipv4 ? QHostAddress( ipv4 ) : address;
}

/** @brief Whether address is one of this machine's own: loopback, or an address of one of its interfaces. */
bool isOwnAddress( const QHostAddress& address )
{
  const QHostAddress host = folded( address );
  if( host.isNull() )
    return false;
  if( host.isLoopback() )
    return true;
  const QList<QHostAddress> own_addresses = QNetworkInterface::allAddresses();
  return std::ranges::any_of( own_addresses, [ &host ]( const QHostAddress& own ) { return folded( own ).isEqual( host ); } );
}

} // anonymous namespace

void Core::wireConnectionTestRunner()
{
  connect( &m_connectionTestRunner, &ConnectionTestRunner::dialRequested, this, &Core::connectionTestDialRequested );
  connect( &m_connectionTestRunner, &ConnectionTestRunner::linkEndRequested, this, &Core::connectionTestLinkEndRequested );
  connect( &m_connectionTestRunner, &ConnectionTestRunner::wayBackRequested, this, &Core::connectionTestWayBackRequested );
  connect( &m_connectionTestRunner, &ConnectionTestRunner::stepsChanged, this, &Core::connectionTestStepsChanged );
  connect( &m_connectionTestRunner, &ConnectionTestRunner::finished, this, &Core::connectionTestFinished );
  connect( &m_connectionTestRunner, &ConnectionTestRunner::messageSendRequested, this, &Core::sendConnectionTestMessage );
}

void Core::setConnectionTestConfig( const ConnectionTestConfig& connection_test_config )
{
  m_connectionTestRunner.setConfig( connection_test_config );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "a connection test waits" << connection_test_config.connectionTestReplyMsecs << "ms for its reply,"
                     << connection_test_config.connectionTestDeadlineMsecs << "ms in all; a dial back may stay silent" << connection_test_config.connectionTestWayBackMsecs
                     << "ms, at most" << connection_test_config.connectionTestWayBackBurst << "at once per requester";
}

QUuid Core::startConnectionTest( const HostEndpoint& endpoint, QString* refusal )
{
  const auto refuse = [ refusal ]( const QString& code )
  {
    if( refusal != nullptr )
      *refusal = code;
    return QUuid();
  };

  if( !endpoint.isValid() )
    return refuse( QStringLiteral( "invalidAddress" ) );
  if( !m_networkStarted )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refused a connection test of" << qPrintable( endpoint.toString() ) << "-- the network is not started";
    return refuse( QStringLiteral( "networkNotStarted" ) );
  }

  ConnectionTestFacts our_side;
  our_side.localListenPort = m_localListenPort;
  our_side.firewallVerdict = m_firewallWatcher.verdict();
  const QUuid test_id = m_connectionTestRunner.start( endpoint, NetworkDefaults::c_listenerPort, our_side );
  if( test_id.isNull() )
    return refuse( QStringLiteral( "connectionTestRunning" ) );
  return test_id;
}

void Core::onConnectionTestLookedUp( const QUuid& test_id, const QList<QHostAddress>& addresses, const NetworkAddress& chosen, bool is_this_device )
{
  bool is_on_own_network = false;
  QString own_network_name;
  if( chosen.isHostAddressValid() )
  {
    const QHostAddress target_host = chosen.hostAddress();
    for( const JoinedNetwork& network : m_networkClassifier.joinedNetworks() )
    {
      for( const QNetworkAddressEntry& entry : network.addressEntries )
      {
        if( entry.ip().protocol() == target_host.protocol() && target_host.isInSubnet( entry.ip(), entry.prefixLength() ) )
        {
          is_on_own_network = true;
          own_network_name = network.name;
          break;
        }
      }
      if( is_on_own_network )
        break;
    }
  }
  m_connectionTestRunner.noteLookedUp( test_id, addresses, chosen, is_this_device, is_on_own_network, own_network_name );
}

void Core::onConnectionTestAlreadyConnected( const QUuid& test_id, VNumber user_id, quint64 link_id )
{
  m_connectionTestRunner.noteAlreadyConnected( test_id, user_id, link_id, m_userManager.findUser( user_id ).systemInfo().appVersion() );
}

void Core::onConnectionTestDialed( const QUuid& test_id, VNumber user_id, quint64 link_id, qint64 connect_msecs )
{
  m_connectionTestRunner.noteDialed( test_id, user_id, link_id, connect_msecs, m_userManager.findUser( user_id ).systemInfo().appVersion() );
}

void Core::sendConnectionTestMessage( VNumber user_id, const Message& message )
{
  if( message.type() == Message::Type::ConnectionTestRequest
      && m_unknownTypeLedger.isTypeRefused( user_id, static_cast<qint32>( Message::Type::ConnectionTestRequest ) ) )
  {
    m_connectionTestRunner.noteRequestRefused( user_id );
    return;
  }
  post( user_id, message, SmartOutbox::Kind::Fresh );
}

void Core::onConnectionTestRequestReceived( VNumber sender_user_id, const Message& message )
{
  if( m_deliveringRelayedMessage )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring a connection test request relayed from user id" << sender_user_id << "-- a test is answered over its own link only";
    return;
  }

  bool ok = false;
  const ConnectionTestRequestPayload request = ConnectionTestRequestPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }
  const User user = m_userManager.findUser( sender_user_id );
  if( !user.isValid() )
    return;

  ConnectionTestRunner::AnswerFacts facts;
  facts.requesterId = sender_user_id;
  facts.requesterUuid = user.privateUuid();
  facts.isDialedHostOwn = isOwnAddress( QHostAddress( request.dialedHost() ) );
  facts.listenPort = m_localListenPort;
  facts.appVersion = m_userManager.localUser().systemInfo().appVersion();

  // The requester as the link the test dialed shows it; that link may be
  // gone already (a duplicate closed), then the one we use now.
  const QList<PeerLink> links = m_peerLinks.links( sender_user_id );
  const quint64 primary_link_id = m_peerLinks.primaryLinkId( sender_user_id );
  const PeerLink* chosen_link = nullptr;
  for( const PeerLink& link : links )
  {
    if( link.linkId == request.linkId() )
      chosen_link = &link;
    else if( chosen_link == nullptr && link.linkId == primary_link_id )
      chosen_link = &link;
  }
  if( chosen_link != nullptr && chosen_link->linkClass != PeerLink::Class::Bluetooth )
    facts.observedAddress = chosen_link->remoteAddress;

  qCDebug( lcCore ) << qPrintable( objectName() ) << "connection test" << qPrintable( request.testId().toString( QUuid::WithoutBraces ) ) << "from user id" << sender_user_id
                     << "dialed" << qPrintable( LogText::quoted( request.dialedHost() ) ) << "port" << request.dialedPort() << "-- ours:" << facts.isDialedHostOwn
                     << ", it is at" << qPrintable( facts.observedAddress.toString() );
  m_connectionTestRunner.answer( request, facts );
}

void Core::onConnectionTestReplyReceived( VNumber sender_user_id, const Message& message )
{
  bool ok = false;
  const ConnectionTestReplyPayload reply = ConnectionTestReplyPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }
  m_connectionTestRunner.noteReply( sender_user_id, reply );
}
