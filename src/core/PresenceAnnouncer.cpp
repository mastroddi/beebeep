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



#include "PresenceAnnouncer.h"
#include "AnnounceBindingPayload.h"
#include "AnnouncePayload.h"
#include "ByePayload.h"
#include "CircleSight.h"
#include "CircleToken.h"
#include "Log.h"
#include "NetworkDiscoveryProtocol.h"
#include "NetworkStats.h"
#include "SigningIdentity.h"

#include <QThread>

#include <algorithm>
#include <limits>

namespace
{

/** The scope key of a joined network's interface: a network change on the same interface is another scope, so another id. */
QString interfaceScope( const JoinedNetwork& network )
{
  return QStringLiteral( "if:%1:%2" ).arg( network.interfaceIndex ).arg( network.networkId );
}

} // anonymous namespace

PresenceAnnouncer::PresenceAnnouncer( const QUuid& local_uuid, SmartAnnounceSchedule::MonotonicClock clock, SmartAnnounceSchedule::RandomBelow random,
                                      SmartAnnounceIdSchedule::IdFactory id_factory, QObject* parent )
  : QObject( parent ),
    m_localUuid( local_uuid ),
    m_clock( clock ),
    m_schedule( AnnounceConfig(), clock, random ),
    m_ids( clock, random, std::move( id_factory ) )
{
  setObjectName( "PresenceAnnouncer" );
  const AnnounceConfig defaults;
  m_unreachedAnswer.setConfig( defaults.unreachedAnswerSecs, defaults.unreachedAnswerMaxSecs, static_cast<qint64>( defaults.validityMaxSecs ) * 1000 );
  m_answerBudget.setLimits( defaults.answersPerSource, static_cast<qint64>( defaults.answerSourceWindowSecs ) * 1000, defaults.answerSourcesMax );
  m_ids.setPeriod( defaults.idPeriodSecs, defaults.renewalJitterMinPercent );
  m_ids.setScopes( { SmartAnnounceIdSchedule::unicastScope() } );

  // Plain value members: parented so that moveToThread() takes them along.
  m_byeRepeatTimer.setParent( this );
  m_byeRepeatTimer.setSingleShot( true );
  m_dueTimer.setParent( this );
  m_dueTimer.setSingleShot( true );

  connect( &m_dueTimer, &QTimer::timeout, this, &PresenceAnnouncer::service );
  connect( &m_byeRepeatTimer, &QTimer::timeout, this, [ this ]()
  {
    // A restart() inside the repeat's wait has already announced us again: a late Bye would withdraw it.
    if( m_schedule.isRunning() || m_departureDatagrams.isEmpty() )
      return;
    emit datagramReady( m_departureDatagrams );
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteByeSent();
  } );
}

PresenceAnnouncer::~PresenceAnnouncer() = default;

void PresenceAnnouncer::setNetworkStats( NetworkStats* p_network_stats ) noexcept
{
  mp_networkStats = p_network_stats;
}

void PresenceAnnouncer::start( quint16 listen_port, const DiscoveryDatagramKey& key, const DiscoveryDatagramKey& listen_only_key )
{
  m_listenPort = listen_port;
  m_key = key;
  m_listenOnlyKey = listen_only_key;

  m_isStarted = true;
  m_isDeparted = false;
  m_verifiesLeftThisTick = m_config.maxNewPeerVerifiesPerTick;
  m_ids.renewAll(); // a new start is a new id everywhere
  noteOwnIds();

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "starts announcing TCP port" << m_listenPort << ( m_key.isValid() ? "sealed" : "in clear" )
                       << "under" << m_ids.scopes().size() << "anonymous id(s)";
  m_schedule.start();
  service();
}

void PresenceAnnouncer::stop()
{
  if( m_isStarted && m_schedule.isRunning() )
  {
    const QHash<int, QByteArray> byes = buildByes();
    if( !byes.isEmpty() )
    {
      emit datagramReady( byes );
      if( mp_networkStats != Q_NULLPTR )
        mp_networkStats->noteByeSent();
      if( m_config.byeRepeatMsecs > 0 )
      {
        QThread::msleep( static_cast<unsigned long>( m_config.byeRepeatMsecs ) );
        emit datagramReady( byes );
        if( mp_networkStats != Q_NULLPTR )
          mp_networkStats->noteByeSent();
      }
    }
  }

  m_isStarted = false;
  m_isDeparted = false;
  m_schedule.stop();
  m_dueTimer.stop();
  m_byeRepeatTimer.stop();
  m_departureDatagrams.clear();
  m_lastAnnounces.clear();
  m_lastUnicastAnnounce.clear();
  m_roundAnnounce.clear();
  m_memory.clear();
  m_heardPeers = 0;
  m_pendingAnswers.clear();
  m_answerBudget.clear();
  m_key = DiscoveryDatagramKey();
  m_listenOnlyKey = DiscoveryDatagramKey();
}

bool PresenceAnnouncer::isAnnouncing() const noexcept
{
  return m_isStarted && m_schedule.isRunning();
}

void PresenceAnnouncer::setJoinedNetworks( const QList<JoinedNetwork>& joined_networks )
{
  QHash<int, QString> scope_of_interface;
  QStringList scopes{ SmartAnnounceIdSchedule::unicastScope() };
  for( const JoinedNetwork& network : joined_networks )
  {
    if( network.interfaceIndex <= 0 || scope_of_interface.contains( network.interfaceIndex ) )
      continue;
    scope_of_interface.insert( network.interfaceIndex, interfaceScope( network ) );
    scopes.append( interfaceScope( network ) );
  }
  m_scopeOfInterface = scope_of_interface;
  if( !m_ids.setScopes( scopes ) )
    return;
  // **Every id is new**, not only the changed scope's: a network change is a moment a listener could tie the old ids to the new.
  m_lastAnnounces.clear();
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "announces under" << scopes.size() << "new anonymous id(s) -- the joined networks changed";
  noteOwnIds();
}

void PresenceAnnouncer::setBindings( const QHash<QByteArray, QUuid>& bindings )
{
  m_bindings = bindings;
}

QList<OwnAnnounceScope> PresenceAnnouncer::ownScopes() const
{
  QList<OwnAnnounceScope> scopes;
  for( const QString& scope : m_ids.scopes() )
  {
    OwnAnnounceScope own;
    own.scope = scope;
    own.interfaceIndex = m_scopeOfInterface.key( scope, 0 );
    if( const AnnounceId* current = m_ids.current( scope ); current != nullptr )
    {
      own.currentId = current->id();
      own.currentProof = AnnounceBindingPayload::proofOf( current->signingIdentity(), m_localUuid );
    }
    if( const AnnounceId* next = m_ids.next( scope ); next != nullptr )
    {
      own.nextId = next->id();
      own.nextProof = AnnounceBindingPayload::proofOf( next->signingIdentity(), m_localUuid );
    }
    own.nextTakesOverInSecs = static_cast<quint32>( std::max<qint64>( 0, m_ids.msecsUntilRotation( scope ) ) / 1000 );
    scopes.append( own );
  }
  return scopes;
}

void PresenceAnnouncer::noteOwnIds()
{
  const qint64 now_msecs = m_clock();
  // The ids no longer current or next start their way out; ours now are marked as live.
  for( auto it = m_ownIds.begin(); it != m_ownIds.end(); ++it )
  {
    if( it.value() == 0 )
      it.value() = now_msecs;
  }
  const QList<OwnAnnounceScope> scopes = ownScopes();
  for( const OwnAnnounceScope& scope : scopes )
  {
    m_ownIds.insert( scope.currentId, 0 );
    m_ownIds.insert( scope.nextId, 0 );
  }
  emit ownIdsChanged( scopes );
}

void PresenceAnnouncer::noteDialFailed( const NetworkAddress& network_address )
{
  m_unreachedAnswer.noteDialFailed( network_address );
}

void PresenceAnnouncer::noteLinked( const QUuid& uuid )
{
  for( auto it = m_bindings.cbegin(); it != m_bindings.cend(); ++it )
  {
    if( it.value() == uuid )
      m_unreachedAnswer.noteLinked( it.key() );
  }
}

void PresenceAnnouncer::setAnswerAdmission( AnswerAdmission admission )
{
  m_answerAdmission = std::move( admission );
}

void PresenceAnnouncer::setConfig( const AnnounceConfig& config )
{
  m_config = config;
  m_schedule.setConfig( config );
  m_ids.setPeriod( config.idPeriodSecs, config.renewalJitterMinPercent );
  m_unreachedAnswer.setConfig( config.unreachedAnswerSecs, config.unreachedAnswerMaxSecs, static_cast<qint64>( config.validityMaxSecs ) * 1000 );
  m_answerBudget.setLimits( config.answersPerSource, static_cast<qint64>( config.answerSourceWindowSecs ) * 1000, config.answerSourcesMax );
  m_verifiesLeftThisTick = std::min( m_verifiesLeftThisTick, m_config.maxNewPeerVerifiesPerTick );
  service();
}

void PresenceAnnouncer::setLocalAnnounce( const LocalAnnounce& local_announce )
{
  if( local_announce == m_localAnnounce )
    return;
  m_localAnnounce = local_announce;
  m_roundAnnounce.clear(); // its circles and class are the old ones
  if( circlesCount() )
    m_memory.judgeSightAgain( CircleSight::Facts{ m_localAnnounce.circles, m_localAnnounce.nodeClass } );
  // Informs, asks nobody to dial: not "new here". Quiet while departed: the return announces it anyway.
  if( isAnnouncing() )
  {
    m_schedule.requestImmediate( false );
    service();
  }
}

void PresenceAnnouncer::setListenPort( quint16 listen_port )
{
  if( listen_port == m_listenPort )
    return;
  m_listenPort = listen_port;
  m_roundAnnounce.clear(); // it says the old one
}

bool PresenceAnnouncer::circlesCount() const noexcept
{
  return m_key.isValid();
}

void PresenceAnnouncer::restart()
{
  if( !m_isStarted )
    return;
  m_isDeparted = false;
  m_departureDatagrams.clear();
  m_ids.renewAll(); // a wake-up or the network back: maybe another place, so new ids
  m_lastAnnounces.clear();
  noteOwnIds();
  m_schedule.start();
  service();
}

bool PresenceAnnouncer::requestAnnounce()
{
  if( !m_isStarted )
    return false;

  // After a depart() the schedule is quiet: a request is a return.
  if( !m_schedule.isRunning() )
  {
    restart();
    return true;
  }

  const bool at_once = m_schedule.requestImmediate( true );
  service();
  return at_once;
}

void PresenceAnnouncer::depart()
{
  if( !isAnnouncing() )
    return;

  m_isDeparted = true;
  m_schedule.stop();
  m_dueTimer.stop();
  m_pendingAnswers.clear();
  m_departureDatagrams = buildByes();
  if( m_departureDatagrams.isEmpty() )
    return;

  emit datagramReady( m_departureDatagrams );
  if( mp_networkStats != Q_NULLPTR )
    mp_networkStats->noteByeSent();
  if( m_config.byeRepeatMsecs > 0 )
    m_byeRepeatTimer.start( m_config.byeRepeatMsecs );
}

void PresenceAnnouncer::onTickEvent()
{
  if( !m_isStarted )
    return;

  m_verifiesLeftThisTick = m_config.maxNewPeerVerifiesPerTick;
  const qint64 now_msecs = m_clock();
  m_memory.prune( now_msecs );
  m_heardPeers = m_memory.heardPeers( now_msecs );
  // An id of ours stays worth dropping while an echo of it may still arrive: as long as the longest claim.
  const qint64 forget_msecs = static_cast<qint64>( m_config.validityMaxSecs ) * 1000;
  m_ownIds.removeIf( [ now_msecs, forget_msecs ]( const auto& item ) { return item.value() != 0 && now_msecs - item.value() > forget_msecs; } );
  service();
}

void PresenceAnnouncer::onDatagramReceived( const QByteArray& datagram, const QHostAddress& sender_address, quint16 sender_port, quint16 arrival_port,
                                            int interface_index, const QHostAddress& destination_address )
{
  if( !m_isStarted || m_isDeparted )
    return;

  DiscoveryDatagramKind kind = DiscoveryDatagramKind::Announce;
  QByteArray payload;
  DiscoveryDatagramRefusal refusal = DiscoveryDatagramRefusal::None;
  if( !NetworkDiscoveryProtocol::unpackDatagram( datagram, m_key, kind, payload, &refusal ) )
  {
    // Another group's password, another version, garbage: silent (a hostile LAN could fill the log).
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteDiscoveryDatagramDropped();
    if( isOfOwnPasswordNotApplied( datagram ) )
    {
      emit ownPasswordHeard( sender_address );
      return;
    }
    if( isOfOtherPassword( datagram, refusal ) )
    {
      if( mp_networkStats != Q_NULLPTR )
        mp_networkStats->noteDiscoveryDatagramOfOtherPassword();
      emit otherPasswordHeard( sender_address );
    }
    return;
  }

  switch( kind )
  {
  case DiscoveryDatagramKind::Announce:
    onAnnounceReceived( payload, sender_address, sender_port, arrival_port, interface_index, destination_address );
    break;
  case DiscoveryDatagramKind::Bye:
    onByeReceived( payload );
    break;
  case DiscoveryDatagramKind::NumDiscoveryDatagramKinds:
    break; // unpackDatagram() never returns it
  }
}

bool PresenceAnnouncer::isOfOwnPasswordNotApplied( const QByteArray& datagram ) const
{
  if( !m_listenOnlyKey.isValid() )
    return false;
  // **Opened to be told, never read**: the payload goes out of scope here.
  DiscoveryDatagramKind kind = DiscoveryDatagramKind::Announce;
  QByteArray payload;
  return NetworkDiscoveryProtocol::unpackDatagram( datagram, m_listenOnlyKey, kind, payload );
}

bool PresenceAnnouncer::isOfOtherPassword( const QByteArray& datagram, DiscoveryDatagramRefusal refusal ) const
{
  switch( refusal )
  {
  case DiscoveryDatagramRefusal::SealNotOpened:
    return true;
  case DiscoveryDatagramRefusal::OtherForm:
    break;
  case DiscoveryDatagramRefusal::None:
  case DiscoveryDatagramRefusal::NotOurs:
    return false;
  }
  if( !m_key.isValid() )
    return true; // a sealed one while we have no password: its shape is all there is to judge

  // In clear while we have a password: only a payload that decodes is a BeeBEEP's, never stray bytes after our magic.
  DiscoveryDatagramKind kind = DiscoveryDatagramKind::Announce;
  QByteArray payload;
  if( !NetworkDiscoveryProtocol::unpackDatagram( datagram, DiscoveryDatagramKey(), kind, payload ) )
    return false;
  bool decoded = false;
  switch( kind )
  {
  case DiscoveryDatagramKind::Announce:
  {
    const AnnouncePayload announce = AnnouncePayload::fromByteArray( payload, &decoded );
    return decoded && announce.isWellFormed();
  }
  case DiscoveryDatagramKind::Bye:
  {
    const ByePayload bye = ByePayload::fromByteArray( payload, &decoded );
    return decoded && bye.isWellFormed();
  }
  case DiscoveryDatagramKind::NumDiscoveryDatagramKinds:
    break;
  }
  return false;
}

void PresenceAnnouncer::service()
{
  if( !m_isStarted )
    return;

  const qint64 now_msecs = m_clock();
  if( m_ids.rotateDue() )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "rotates an anonymous id at the end of its period";
    noteOwnIds();
  }
  while( const std::optional<SmartAnnounceSchedule::Due> due = m_schedule.takeDue( m_heardPeers ) )
    sendAnnounce( *due );
  if( mp_networkStats != Q_NULLPTR )
    mp_networkStats->noteAnnounceSchedule( m_schedule.periodMsecs(), m_heardPeers );

  // The due answers leave the list first and are sent after the loop: no emit while it is being walked.
  QList<PendingAnswer> due_answers;
  qint64 next_answer_msecs = -1;
  for( auto it = m_pendingAnswers.begin(); it != m_pendingAnswers.end(); )
  {
    if( it->dueAtMsecs > now_msecs )
    {
      next_answer_msecs = next_answer_msecs < 0 ? it->dueAtMsecs - now_msecs : std::min( next_answer_msecs, it->dueAtMsecs - now_msecs );
      ++it;
      continue;
    }
    due_answers.append( *it );
    it = m_pendingAnswers.erase( it );
  }
  for( const PendingAnswer& answer : std::as_const( due_answers ) )
  {
    const QByteArray datagram = answerDatagram( answer );
    if( datagram.isEmpty() )
      continue;
    emit unicastReady( datagram, answer.address, answer.port );
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteBootstrapAnswerSent();
  }

  // One timer for all three: whichever is due first.
  qint64 wait_msecs = m_schedule.msecsUntilDue();
  if( next_answer_msecs >= 0 )
    wait_msecs = wait_msecs < 0 ? next_answer_msecs : std::min( wait_msecs, next_answer_msecs );
  if( const qint64 rotation_msecs = m_ids.msecsUntilNextRotation(); rotation_msecs >= 0 && isAnnouncing() )
    wait_msecs = wait_msecs < 0 ? rotation_msecs : std::min( wait_msecs, rotation_msecs );
  if( wait_msecs < 0 )
    m_dueTimer.stop();
  else
    m_dueTimer.start( static_cast<int>( std::min<qint64>( wait_msecs, std::numeric_limits<int>::max() ) ) );
}

QByteArray PresenceAnnouncer::answerDatagram( const PendingAnswer& answer ) const
{
  const QByteArray on_interface = m_lastAnnounces.value( answer.interfaceIndex );
  if( !on_interface.isEmpty() )
    return on_interface;
  return lastAnnounceDatagram();
}

QByteArray PresenceAnnouncer::roundAnnounceDatagram()
{
  if( !isAnnouncing() || m_lastUnicastAnnounce.isEmpty() )
    return QByteArray();
  const AnnounceId* id = m_ids.current( SmartAnnounceIdSchedule::unicastScope() );
  if( id == nullptr )
    return QByteArray();
  if( m_roundAnnounce.isEmpty() || m_roundAnnounceId != id->id() )
  {
    m_roundAnnounceId = id->id();
    AnnouncePayload announce = announceOfOurs( true, m_lastValiditySecs );
    m_roundAnnounce = framedAnnounce( SmartAnnounceIdSchedule::unicastScope(), announce, announcesTokens() );
  }
  return m_roundAnnounce;
}

bool PresenceAnnouncer::announcesTokens() const
{
  // **Tokens only under a network password**, sealed with it: whoever reads
  // them holds the password. In clear they would be a fingerprint for any
  // listener; without one the link judges sight instead.
  return circlesCount() && !m_localAnnounce.circles.isEmpty();
}

AnnouncePayload PresenceAnnouncer::announceOfOurs( bool new_here, quint32 validity_secs ) const
{
  AnnouncePayload announce;
  announce.setListenPort( m_listenPort );
  announce.setValiditySecs( validity_secs );
  announce.setNewHere( new_here );
  announce.setRelay( m_localAnnounce.nodeClass == NodeClass::Relay );
  return announce;
}

QByteArray PresenceAnnouncer::framedAnnounce( const QString& scope, AnnouncePayload& announce, bool with_tokens )
{
  AnnounceId* id = m_ids.current( scope );
  if( id == nullptr || !id->isValid() )
    return QByteArray();
  announce.setCircleTokens( with_tokens ? CircleToken::ofAll( m_localAnnounce.circles, id->id() ) : QList<QByteArray>() );
  announce.setCounter( id->next() );
  if( !announce.sign( id->signingIdentity() ) )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "could not sign its Announce -- not sent";
    return QByteArray();
  }
  const QByteArray datagram = NetworkDiscoveryProtocol::packDatagram( DiscoveryDatagramKind::Announce, announce.toByteArray(), m_key );
  if( datagram.isEmpty() )
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "could not frame its Announce -- not sent";
  return datagram;
}

void PresenceAnnouncer::sendAnnounce( const SmartAnnounceSchedule::Due& due )
{
  AnnouncePayload announce = announceOfOurs( due.newHere, due.validitySecs );
  const bool with_tokens = announcesTokens();

  // One datagram per interface, under its own scope's id, and one for the unicast runs.
  QHash<int, QByteArray> per_interface;
  for( auto it = m_scopeOfInterface.cbegin(); it != m_scopeOfInterface.cend(); ++it )
  {
    const QByteArray datagram = framedAnnounce( it.value(), announce, with_tokens );
    if( !datagram.isEmpty() )
      per_interface.insert( it.key(), datagram );
  }
  const QByteArray unicast_datagram = framedAnnounce( SmartAnnounceIdSchedule::unicastScope(), announce, with_tokens );
  if( per_interface.isEmpty() && unicast_datagram.isEmpty() )
    return;

  m_lastAnnounces = per_interface;
  m_lastUnicastAnnounce = unicast_datagram;
  m_lastValiditySecs = due.validitySecs;
  // "New here" itself, it serves a round as it is; else the round's is signed again, when an address needs it.
  m_roundAnnounce = due.newHere ? unicast_datagram : QByteArray();
  m_roundAnnounceId = announce.id();
  if( !per_interface.isEmpty() )
    emit datagramReady( per_interface );
  if( mp_networkStats != Q_NULLPTR )
    mp_networkStats->noteAnnounceSent();
  if( due.newHere )
    emit newHereAnnounced();
}

QHash<int, QByteArray> PresenceAnnouncer::buildByes()
{
  QHash<int, QByteArray> byes;
  for( auto it = m_scopeOfInterface.cbegin(); it != m_scopeOfInterface.cend(); ++it )
  {
    AnnounceId* id = m_ids.current( it.value() );
    if( id == nullptr || !id->isValid() )
      continue;
    ByePayload bye( id->next() );
    if( !bye.sign( id->signingIdentity() ) )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "could not sign its Bye -- not sent";
      continue;
    }
    const QByteArray datagram = NetworkDiscoveryProtocol::packDatagram( DiscoveryDatagramKind::Bye, bye.toByteArray(), m_key );
    if( !datagram.isEmpty() )
      byes.insert( it.key(), datagram );
  }
  return byes;
}

void PresenceAnnouncer::onAnnounceReceived( const QByteArray& payload, const QHostAddress& sender_address, quint16 sender_port, quint16 arrival_port,
                                            int interface_index, const QHostAddress& destination_address )
{
  bool decoded = false;
  const AnnouncePayload announce = AnnouncePayload::fromByteArray( payload, &decoded );
  if( !decoded || !announce.isWellFormed() )
  {
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteDiscoveryDatagramDropped();
    return;
  }

  const QByteArray& id = announce.id();
  if( m_ownIds.contains( id ) )
    return; // ours, looped back or echoed through another interface

  if( m_memory.isStale( id, announce.counter() ) )
  {
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteAnnounceStale();
    return;
  }

  // **A known id is always verified**: a budget or a "failed once this
  // tick" mark on it would let one replayed datagram per tick shadow the
  // id's real renewals.
  if( !m_memory.isKnown( id ) && !spendVerify() )
  {
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteAnnounceRejected();
    return;
  }

  if( !announce.verify() )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "drops an Announce whose signature does not verify, from" << qPrintable( sender_address.toString() );
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteAnnounceRejected();
    return;
  }

  const qint64 now_msecs = m_clock();
  const DiscoveryPeerMemory::Heard heard = m_memory.noteAnnounce( id, announce.counter(), interface_index, announce.validitySecs(), now_msecs,
                                                                  m_config.validityMinSecs, m_config.validityMaxSecs );
  if( mp_networkStats != Q_NULLPTR )
    mp_networkStats->noteAnnounceHeard();

  // Heard in clear: no tokens by design, in sight here -- the link judges.
  const bool circles_count = circlesCount();
  const CircleSight::Facts local{ m_localAnnounce.circles, m_localAnnounce.nodeClass };
  const bool in_sight = !circles_count || CircleSight::inSight( local, CircleSight::heard( local.circles, announce.circleTokens(), id, announce.isRelay() ) );
  const bool came_into_sight = m_memory.noteSight( id, announce.circleTokens(), announce.isRelay(), in_sight );

  m_unreachedAnswer.noteHeard( id, NetworkAddress( sender_address, announce.listenPort() ), announce.isNewHere(), now_msecs );
  const bool answers_newcomer = SmartAnnounceSchedule::answersNewcomer( announce.isNewHere(), heard );
  // A renewal of an id our dial never reached: answered too, at most once
  // an interval, so a side whose firewall drops every dial in still hears us.
  const bool answers_unreached = !answers_newcomer && in_sight && m_unreachedAnswer.answersNow( id, now_msecs );
  if( in_sight && ( answers_newcomer || answers_unreached ) && isAnnouncing() && admitsAnswer( id, sender_address, sender_port, arrival_port, now_msecs ) )
  {
    cancelAnswer( id ); // one per id: a newer start replaces it
    PendingAnswer answer;
    answer.id = id;
    answer.address = sender_address;
    answer.port = sender_port;
    answer.dueAtMsecs = now_msecs + m_schedule.bootstrapDelayMsecs( answers_newcomer ? m_heardPeers : m_unreachedAnswer.unreachedCount() );
    answer.interfaceIndex = interface_index;
    m_pendingAnswers.append( answer );
    if( answers_unreached )
    {
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "answers" << qPrintable( sender_address.toString() )
                           << "-- heard, never reached by our dials";
      if( mp_networkStats != Q_NULLPTR )
        mp_networkStats->noteUnreachedAnswerSent();
    }
    service(); // arms the timer for it
  }

  HeardAnnounce accepted;
  accepted.announce = announce;
  accepted.address = NetworkAddress( sender_address, announce.listenPort() );
  accepted.interfaceIndex = interface_index;
  accepted.destinationAddress = destination_address;
  const bool dials = SmartAnnounceSchedule::dialsAnnouncer( announce.isNewHere(), heard );
  if( !in_sight && dials )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "does not dial" << qPrintable( accepted.address.toString() ) << "-- out of sight of our circles";
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteDialWithheldOutOfSight();
  }
  emit announceAccepted( accepted );

  if( in_sight && ( dials || came_into_sight ) )
    emit peerAnnounced( accepted.address, destination_address, m_bindings.value( id ) );
}

void PresenceAnnouncer::onByeReceived( const QByteArray& payload )
{
  bool decoded = false;
  const ByePayload bye = ByePayload::fromByteArray( payload, &decoded );
  if( !decoded || !bye.isWellFormed() )
  {
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteDiscoveryDatagramDropped();
    return;
  }

  if( m_ownIds.contains( bye.id() ) )
    return;

  // An id never heard, a repeat or a replay costs no verify at all: there is nothing to withdraw.
  if( !m_memory.isKnown( bye.id() ) || m_memory.isStale( bye.id(), bye.counter() ) )
  {
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteAnnounceStale();
    return;
  }

  if( !bye.verify() )
  {
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteAnnounceRejected();
    return;
  }

  m_memory.noteBye( bye.id(), bye.counter() );
  cancelAnswer( bye.id() );
  m_unreachedAnswer.forget( bye.id() );
  if( mp_networkStats != Q_NULLPTR )
    mp_networkStats->noteByeHeard();
  emit byeAccepted( bye.id(), bye.counter() );
}

bool PresenceAnnouncer::admitsAnswer( const QByteArray& id, const QHostAddress& address, quint16 port, quint16 arrival_port, qint64 now_msecs )
{
  // A datagram's source is whatever its sender writes, and answering it aims our datagram there.
  if( m_answerAdmission && !m_answerAdmission( address, port, arrival_port ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "does not answer" << qPrintable( NetworkAddress( address, port ).toString() )
                         << "-- not on our networks at the port it came in on, nor a host to contact";
    return false;
  }
  // **The answer is our Announce, whichever id asked**: one already waiting for that endpoint (another id's,
  // the same id's own start's) answers this one too.
  if( std::ranges::any_of( m_pendingAnswers, [ & ]( const PendingAnswer& waiting )
  {
    return waiting.address == address && waiting.port == port && waiting.id != id;
  } ) )
    return false;
  const bool replaces_own = std::ranges::any_of( m_pendingAnswers, [ & ]( const PendingAnswer& waiting )
  {
    return waiting.id == id;
  } );
  if( replaces_own )
    return true; // its budget was counted when it was first decided
  if( m_pendingAnswers.size() >= m_config.answersPendingMax )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "does not answer" << qPrintable( address.toString() ) << "--" << m_pendingAnswers.size()
                         << "answers already waiting";
    return false;
  }
  if( !m_answerBudget.takes( address, now_msecs ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "does not answer" << qPrintable( address.toString() ) << "-- its"
                         << m_config.answersPerSource << "answers of the window already given";
    return false;
  }
  return true;
}

bool PresenceAnnouncer::spendVerify() noexcept
{
  if( m_verifiesLeftThisTick <= 0 )
    return false;
  --m_verifiesLeftThisTick;
  return true;
}

void PresenceAnnouncer::cancelAnswer( const QByteArray& id )
{
  m_pendingAnswers.removeIf( [ &id ]( const PendingAnswer& answer ) { return answer.id == id; } );
}
