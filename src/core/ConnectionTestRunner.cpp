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

#include "ConnectionTestRunner.h"
#include "DialEndClassification.h"
#include "Log.h"
#include "LogText.h"
#include "SmartConnectionTestDiagnosis.h"

#include <limits>

namespace
{

/** The dial-back budget counts dials, not bytes: a byte bucket that never runs out. */
constexpr qint64 c_unlimitedBytes = std::numeric_limits<qint64>::max() / 4;

/** Most requesters whose budget is tracked at once: past it, a new requester is refused until one fills up again. */
constexpr int c_maxTrackedRequesters = 256;

} // anonymous namespace

ConnectionTestRunner::ConnectionTestRunner( QObject* parent )
  : QObject( parent )
{
  setObjectName( QStringLiteral( "ConnectionTestRunner" ) );
  m_deadlineTimer.setSingleShot( true );
  m_replyTimer.setSingleShot( true );
  connect( &m_deadlineTimer, &QTimer::timeout, this, &ConnectionTestRunner::onDeadline );
  connect( &m_replyTimer, &QTimer::timeout, this, [ this ]()
  {
    if( !m_isRunning || m_facts.reply.has_value() )
      return;
    qCDebug( lcCore ) << qPrintable( objectName() ) << "no reply to connection test" << qPrintable( m_testId.toString( QUuid::WithoutBraces ) ) << "in"
                       << m_config.connectionTestReplyMsecs << "ms";
    m_facts.isReplyTimedOut = true;
    refresh();
  } );
  setConfig( ConnectionTestConfig() );
}

void ConnectionTestRunner::setConfig( const ConnectionTestConfig& connection_test_config )
{
  m_config = connection_test_config;
  mp_wayBackLimiter = std::make_unique<RelayRateLimiter>( m_config.connectionTestWayBackPerTick, m_config.connectionTestWayBackBurst,
                                                          c_unlimitedBytes, c_unlimitedBytes, c_maxTrackedRequesters );
}

QUuid ConnectionTestRunner::start( const HostEndpoint& endpoint, quint16 default_port, const ConnectionTestFacts& our_side )
{
  if( m_isRunning )
    return QUuid();

  m_testId = QUuid::createUuid();
  m_facts = ConnectionTestFacts();
  m_facts.host = endpoint.host;
  m_facts.port = endpoint.port != 0 ? endpoint.port : default_port;
  m_facts.isLiteralAddress = endpoint.isLiteralAddress();
  m_facts.localListenPort = our_side.localListenPort;
  m_facts.firewallVerdict = our_side.firewallVerdict;
  m_steps.clear();
  m_cause.clear();
  m_hasLink = false;
  m_answererId = ID_INVALID;
  m_replyTimer.stop();
  m_isRunning = true;
  m_deadlineTimer.start( m_config.connectionTestDeadlineMsecs );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "connection test" << qPrintable( m_testId.toString( QUuid::WithoutBraces ) ) << "of"
                     << qPrintable( LogText::quoted( m_facts.host ) ) << "port" << m_facts.port << "started";
  refresh();
  emit dialRequested( m_testId, HostEndpoint{ m_facts.host, m_facts.port } );
  return m_testId;
}

void ConnectionTestRunner::noteLookedUp( const QUuid& test_id, const QList<QHostAddress>& addresses, const NetworkAddress& chosen, bool is_this_device,
                                         bool is_on_own_network, const QString& own_network_name )
{
  if( !isCurrent( test_id ) )
    return;

  m_facts.isLookupDone = true;
  m_facts.lookedUpAddresses = addresses;
  m_facts.dialedAddress = chosen;
  if( chosen.isHostAddressValid() )
  {
    m_facts.isDialedAddressThisDevice = is_this_device;
    m_facts.isOnOwnNetwork = is_on_own_network;
    m_facts.ownNetworkName = own_network_name;
  }
  else
  {
    // An address written by hand that is this installation itself: no
    // name to look up, but nothing to dial either -- the name step says so.
    m_facts.isLiteralAddress = false;
    m_facts.isOnlyThisDevice = is_this_device;
  }
  refresh();
}

void ConnectionTestRunner::noteDialRefused( const QUuid& test_id, bool is_blocked )
{
  if( !isCurrent( test_id ) )
    return;
  m_facts.dialEnding = is_blocked ? ConnectionTestFacts::DialEnding::Blocked : ConnectionTestFacts::DialEnding::NotAllowed;
  refresh();
}

void ConnectionTestRunner::noteAlreadyConnected( const QUuid& test_id, VNumber user_id, quint64 link_id, const QString& peer_app_version )
{
  if( !isCurrent( test_id ) )
    return;
  m_facts.dialEnding = ConnectionTestFacts::DialEnding::AlreadyConnected;
  m_facts.peerAppVersion = peer_app_version;
  refresh();
  sendRequest( user_id, link_id );
}

void ConnectionTestRunner::noteDialed( const QUuid& test_id, VNumber user_id, quint64 link_id, qint64 connect_msecs, const QString& peer_app_version )
{
  if( !isCurrent( test_id ) )
  {
    // A test over by its deadline whose dial completed after it: the link
    // is nobody's now, closed as the test would have.
    if( test_id == m_testId )
      emit linkEndRequested( test_id );
    return;
  }
  m_facts.dialEnding = ConnectionTestFacts::DialEnding::Handshaked;
  m_facts.connectMsecs = connect_msecs;
  m_facts.peerAppVersion = peer_app_version;
  m_hasLink = true;
  refresh();
  sendRequest( user_id, link_id );
}

void ConnectionTestRunner::noteDialEnded( const QUuid& test_id, const DialEndFacts& facts, qint64 connect_msecs )
{
  if( !isCurrent( test_id ) )
    return;
  m_facts.dialEndFacts = facts;
  m_facts.dialOutcome = classifyDialEnd( facts );
  m_facts.connectMsecs = connect_msecs;
  m_facts.isLegacyRetrying = false;
  if( facts.handshakeCompleted )
  {
    // A BeeBEEP 6 whose identity this node refused (a blocked person):
    // it answered, and there is no link left to ask it anything.
    m_facts.dialEnding = ConnectionTestFacts::DialEnding::Handshaked;
    m_facts.isReplyTimedOut = true;
  }
  else
  {
    m_facts.dialEnding = ConnectionTestFacts::DialEnding::Ended;
  }
  refresh();
}

void ConnectionTestRunner::noteLegacyRetrying( const QUuid& test_id, const DialEndFacts& facts, qint64 connect_msecs )
{
  if( !isCurrent( test_id ) )
    return;
  m_facts.dialEnding = ConnectionTestFacts::DialEnding::Ended;
  m_facts.dialEndFacts = facts;
  m_facts.dialOutcome = classifyDialEnd( facts );
  m_facts.connectMsecs = connect_msecs;
  m_facts.isLegacyRetrying = true;
  refresh();
}

void ConnectionTestRunner::noteLegacyWithheld( const QUuid& test_id, const DialEndFacts& facts, qint64 connect_msecs, bool search_reaches_legacy )
{
  if( !isCurrent( test_id ) )
    return;
  m_facts.dialEnding = ConnectionTestFacts::DialEnding::Ended;
  m_facts.dialEndFacts = facts;
  m_facts.dialOutcome = classifyDialEnd( facts );
  m_facts.connectMsecs = connect_msecs;
  m_facts.isLegacyRetrying = false;
  m_facts.isLegacyWithheld = true;
  m_facts.isLegacySearchSilent = !search_reaches_legacy;
  refresh();
}

void ConnectionTestRunner::noteLegacyAnswered( const QUuid& test_id )
{
  if( !isCurrent( test_id ) )
    return;
  if( m_facts.dialEnding == ConnectionTestFacts::DialEnding::NotYet )
  {
    // The bridge already held a link there: nothing was dialed, but the
    // path and the port are proven all the same.
    m_facts.dialEnding = ConnectionTestFacts::DialEnding::Ended;
    m_facts.dialEndFacts.reachedPeer = true;
  }
  m_facts.isLegacyRetrying = false;
  m_facts.isLegacyAnswered = true;
  refresh();
}

void ConnectionTestRunner::noteLinkEnded( const QUuid& test_id, bool received_bye, LinkByeReason bye_reason )
{
  if( !isCurrent( test_id ) )
    return;
  m_hasLink = false;
  if( received_bye )
    m_facts.linkEndedBye = bye_reason;
  // Out of sight, it will never answer; anything else may still reply
  // over another link, until the reply's own wait ends.
  if( received_bye && ( bye_reason == LinkByeReason::OutOfSight || bye_reason == LinkByeReason::SightNotDeclared ) && !m_facts.reply.has_value() )
    m_facts.isReplyTimedOut = true;
  refresh();
}

void ConnectionTestRunner::noteReply( VNumber user_id, const ConnectionTestReplyPayload& reply )
{
  if( !m_isRunning || reply.testId() != m_testId || user_id != m_answererId || m_facts.reply.has_value() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring a connection test reply from user id" << user_id << "-- not the running test's answerer";
    return;
  }
  m_replyTimer.stop();
  m_facts.reply = reply;
  refresh();
}

void ConnectionTestRunner::noteRequestRefused( VNumber user_id )
{
  if( !m_isRunning || user_id != m_answererId || m_facts.reply.has_value() )
    return;
  m_replyTimer.stop();
  m_facts.isRequestRefused = true;
  refresh();
}

void ConnectionTestRunner::answer( const ConnectionTestRequestPayload& request, const AnswerFacts& facts )
{
  if( m_pendingAnswers.contains( request.testId() ) )
    return; // the same request twice: one dial back, one reply

  ConnectionTestReplyPayload reply( request.testId() );
  reply.setDialedHostOwn( facts.isDialedHostOwn );
  reply.setDialedPortListener( request.dialedPort() == facts.listenPort );
  reply.setListenPort( facts.listenPort );
  if( facts.observedAddress.isHostAddressValid() )
  {
    reply.setObservedHost( facts.observedAddress.hostAddress().toString() );
    reply.setObservedListenPort( facts.observedAddress.hostPort() );
  }
  reply.setAppVersion( facts.appVersion );

  const auto reply_now = [ this, &reply, &facts ]( ConnectionTestWayBack way_back )
  {
    reply.setWayBack( way_back );
    emit messageSendRequested( facts.requesterId, Message( Message::Type::ConnectionTestReply, reply.toByteArray() ) );
  };

  if( !facts.observedAddress.isHostAddressValid() || !facts.observedAddress.isHostPortValid() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "answers connection test" << qPrintable( request.testId().toString( QUuid::WithoutBraces ) ) << "of user id"
                       << facts.requesterId << "without a way back -- no link shows where it is";
    reply_now( ConnectionTestWayBack::NotTried );
    return;
  }
  if( !mp_wayBackLimiter->tryConsume( facts.requesterUuid, 0 ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "answers connection test" << qPrintable( request.testId().toString( QUuid::WithoutBraces ) ) << "of user id"
                       << facts.requesterId << "without a way back -- it asked for too many too quickly";
    reply_now( ConnectionTestWayBack::RateLimited );
    return;
  }

  m_pendingAnswers.insert( request.testId(), PendingAnswer{ facts.requesterId, reply } );
  emit wayBackRequested( request.testId(), facts.observedAddress, m_config.connectionTestWayBackMsecs );
}

void ConnectionTestRunner::noteWayBack( const QUuid& test_id, ConnectionTestWayBack way_back, qint32 msecs )
{
  const auto it = m_pendingAnswers.find( test_id );
  if( it == m_pendingAnswers.end() )
    return;
  PendingAnswer pending = *it;
  m_pendingAnswers.erase( it );
  pending.reply.setWayBack( way_back );
  pending.reply.setWayBackMsecs( msecs );
  emit messageSendRequested( pending.requesterId, Message( Message::Type::ConnectionTestReply, pending.reply.toByteArray() ) );
}

void ConnectionTestRunner::onTick()
{
  mp_wayBackLimiter->onTick();
}

void ConnectionTestRunner::refresh()
{
  if( !m_isRunning )
    return;

  m_steps = SmartConnectionTestDiagnosis::steps( m_facts );
  emit stepsChanged( m_testId );
  if( !SmartConnectionTestDiagnosis::isFinished( m_steps ) )
    return;

  m_cause = SmartConnectionTestDiagnosis::cause( m_facts, m_steps );
  m_isRunning = false;
  m_deadlineTimer.stop();
  m_replyTimer.stop();
  qCDebug( lcCore ) << qPrintable( objectName() ) << "connection test" << qPrintable( m_testId.toString( QUuid::WithoutBraces ) ) << "finished -- cause"
                     << qPrintable( m_cause );
  if( m_hasLink )
  {
    m_hasLink = false;
    emit linkEndRequested( m_testId );
  }
  emit finished( m_testId );
}

void ConnectionTestRunner::onDeadline()
{
  if( !m_isRunning )
    return;

  qCDebug( lcCore ) << qPrintable( objectName() ) << "connection test" << qPrintable( m_testId.toString( QUuid::WithoutBraces ) ) << "reached its deadline of"
                     << m_config.connectionTestDeadlineMsecs << "ms";
  // Whatever is not known now is final: no name, no answer, no old HELLO, no reply.
  if( !m_facts.isLiteralAddress )
    m_facts.isLookupDone = true;
  if( m_facts.dialEnding == ConnectionTestFacts::DialEnding::NotYet && m_facts.dialedAddress.isHostAddressValid() )
    m_facts.dialEnding = ConnectionTestFacts::DialEnding::Ended;
  m_facts.isLegacyRetrying = false;
  if( !m_facts.reply.has_value() )
    m_facts.isReplyTimedOut = true;
  refresh();

  if( m_isRunning )
  {
    // Nothing above could leave a step pending; were it ever to, the test
    // still ends: the person must never wait for ever.
    qCWarning( lcCore ) << qPrintable( objectName() ) << "connection test" << qPrintable( m_testId.toString( QUuid::WithoutBraces ) ) << "still had a pending step at its deadline";
    m_isRunning = false;
    m_replyTimer.stop();
    if( m_hasLink )
    {
      m_hasLink = false;
      emit linkEndRequested( m_testId );
    }
    emit finished( m_testId );
  }
}

void ConnectionTestRunner::sendRequest( VNumber user_id, quint64 link_id )
{
  if( !m_isRunning || m_answererId != ID_INVALID )
    return;
  m_answererId = user_id;
  const ConnectionTestRequestPayload request( m_testId, m_facts.dialedAddress.hostAddress().toString(), m_facts.dialedAddress.hostPort(), link_id );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "connection test" << qPrintable( m_testId.toString( QUuid::WithoutBraces ) ) << "asks user id" << user_id << "over link" << link_id;
  emit messageSendRequested( user_id, Message( Message::Type::ConnectionTestRequest, request.toByteArray() ) );
  m_replyTimer.start( m_config.connectionTestReplyMsecs );
}

bool ConnectionTestRunner::isTestDialOf( const NetworkAddress& network_address ) const noexcept
{
  if( !m_isRunning || !m_facts.dialedAddress.isHostAddressValid() || !( m_facts.dialedAddress == network_address ) )
    return false;
  return m_facts.dialEnding == ConnectionTestFacts::DialEnding::NotYet || m_hasLink;
}

bool ConnectionTestRunner::isCurrent( const QUuid& test_id ) const noexcept
{
  return m_isRunning && test_id == m_testId;
}
