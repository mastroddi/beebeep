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
#include "AnnouncePayload.h"
#include "ByePayload.h"
#include "CircleSight.h"
#include "Log.h"
#include "NetworkDiscoveryProtocol.h"
#include "NetworkStats.h"
#include "SigningIdentity.h"

#include <QThread>

#include <algorithm>

namespace
{

/** Signature checks per tick for our uuid announced under another key, apart from the new peers' budget: one keeps a warning alive. */
constexpr int c_otherKeyVerifiesPerTick = 1;

} // anonymous namespace
#include <limits>

PresenceAnnouncer::PresenceAnnouncer( const QUuid& local_uuid, SmartAnnounceSchedule::MonotonicClock clock, SmartAnnounceSchedule::RandomBelow random,
                                      QObject* parent )
  : QObject( parent ),
    m_localUuid( local_uuid ),
    m_clock( clock ),
    m_schedule( AnnounceConfig(), clock, std::move( random ) )
{
  setObjectName( "PresenceAnnouncer" );
  const AnnounceConfig defaults;
  m_unreachedAnswer.setConfig( defaults.unreachedAnswerSecs, defaults.unreachedAnswerMaxSecs, static_cast<qint64>( defaults.validityMaxSecs ) * 1000 );

  // Plain value members: parented so that moveToThread() takes them along.
  m_byeRepeatTimer.setParent( this );
  m_byeRepeatTimer.setSingleShot( true );
  m_dueTimer.setParent( this );
  m_dueTimer.setSingleShot( true );

  connect( &m_dueTimer, &QTimer::timeout, this, &PresenceAnnouncer::service );
  connect( &m_byeRepeatTimer, &QTimer::timeout, this, [ this ]()
  {
    // A restart() inside the repeat's wait has already announced us again: a late Bye would withdraw it.
    if( m_schedule.isRunning() || m_departureDatagram.isEmpty() )
      return;
    emit datagramReady( m_departureDatagram, QByteArray() );
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteByeSent();
  } );
}

PresenceAnnouncer::~PresenceAnnouncer() = default;

void PresenceAnnouncer::setSigningIdentity( std::unique_ptr<SigningIdentity> signing_identity, const QByteArray& e2e_public_key )
{
  mp_signingIdentity = std::move( signing_identity );
  m_e2ePublicKey = e2e_public_key;
}

void PresenceAnnouncer::setCounter( const AnnounceCounter& counter )
{
  m_counter = counter;
}

void PresenceAnnouncer::setNetworkStats( NetworkStats* p_network_stats ) noexcept
{
  mp_networkStats = p_network_stats;
}

void PresenceAnnouncer::start( quint16 listen_port, const DiscoveryDatagramKey& key )
{
  m_listenPort = listen_port;
  m_key = key;

  m_isStarted = true;
  m_isDeparted = false;
  m_verifiesLeftThisTick = m_config.maxNewPeerVerifiesPerTick;

  if( !canSign() )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "has no signing identity or counter -- it hears announcements but sends none";
    return;
  }

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "starts announcing TCP port" << m_listenPort << ( m_key.isValid() ? "sealed" : "in clear" );
  m_schedule.start();
  service();
}

void PresenceAnnouncer::stop()
{
  if( m_isStarted && canSign() && m_schedule.isRunning() )
  {
    const QByteArray bye = buildBye();
    if( !bye.isEmpty() )
    {
      emit datagramReady( bye, QByteArray() );
      if( mp_networkStats != Q_NULLPTR )
        mp_networkStats->noteByeSent();
      if( m_config.byeRepeatMsecs > 0 )
      {
        QThread::msleep( static_cast<unsigned long>( m_config.byeRepeatMsecs ) );
        emit datagramReady( bye, QByteArray() );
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
  m_departureDatagram.clear();
  m_lastAnnounceDatagram.clear();
  m_lastAnnounceWithCircles.clear();
  m_memory.clear();
  m_heardPeers = 0;
  m_pendingAnswers.clear();
  m_key = DiscoveryDatagramKey();
}

bool PresenceAnnouncer::isAnnouncing() const noexcept
{
  return m_isStarted && m_schedule.isRunning();
}

void PresenceAnnouncer::noteDialFailed( const NetworkAddress& network_address )
{
  m_unreachedAnswer.noteDialFailed( network_address );
}

void PresenceAnnouncer::noteLinked( const QUuid& uuid )
{
  m_unreachedAnswer.noteLinked( uuid );
}

void PresenceAnnouncer::setConfig( const AnnounceConfig& config )
{
  m_config = config;
  m_schedule.setConfig( config );
  m_unreachedAnswer.setConfig( config.unreachedAnswerSecs, config.unreachedAnswerMaxSecs, static_cast<qint64>( config.validityMaxSecs ) * 1000 );
  m_verifiesLeftThisTick = std::min( m_verifiesLeftThisTick, m_config.maxNewPeerVerifiesPerTick );
  service();
}

void PresenceAnnouncer::setLocalAnnounce( const LocalAnnounce& local_announce )
{
  if( local_announce == m_localAnnounce )
    return;
  const bool sight_changed = local_announce.circles != m_localAnnounce.circles || local_announce.nodeClass != m_localAnnounce.nodeClass;
  m_localAnnounce = local_announce;
  if( sight_changed )
    m_memory.judgeSightAgain( CircleSight::Facts{ m_localAnnounce.circles, m_localAnnounce.nodeClass },
                              [ this ]( int interface_index ) { return m_circleNetworkRule.countsOnInterface( interface_index ); } );
  // Informs, asks nobody to dial: not "new here". Quiet while departed: the return announces it anyway.
  if( m_isStarted && canSign() && m_schedule.isRunning() )
  {
    m_schedule.requestImmediate( false );
    service();
  }
}

void PresenceAnnouncer::setCircleNetworkRule( const CircleNetworkRule& rule )
{
  m_circleNetworkRule = rule;
  // A network that turned Private judges its pairs by circles from now on.
  m_memory.judgeSightAgain( CircleSight::Facts{ m_localAnnounce.circles, m_localAnnounce.nodeClass },
                            [ this ]( int interface_index ) { return m_circleNetworkRule.countsOnInterface( interface_index ); } );
}

void PresenceAnnouncer::restart()
{
  if( !m_isStarted || !canSign() )
    return;
  m_isDeparted = false;
  m_departureDatagram.clear();
  m_schedule.start();
  service();
}

bool PresenceAnnouncer::requestAnnounce()
{
  if( !m_isStarted || !canSign() )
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
  if( !m_isStarted || !canSign() || !m_schedule.isRunning() )
    return;

  m_isDeparted = true;
  m_schedule.stop();
  m_dueTimer.stop();
  m_pendingAnswers.clear();
  m_departureDatagram = buildBye();
  if( m_departureDatagram.isEmpty() )
    return;

  emit datagramReady( m_departureDatagram, QByteArray() );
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
  m_otherKeyVerifiesLeftThisTick = c_otherKeyVerifiesPerTick;
  const qint64 now_msecs = m_clock();
  m_memory.prune( now_msecs );
  m_heardPeers = m_memory.heardPeers( now_msecs );
  service();
}

void PresenceAnnouncer::onDatagramReceived( const QByteArray& datagram, const QHostAddress& sender_address, quint16 sender_port, int interface_index,
                                            const QHostAddress& destination_address )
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
    if( isOfOtherPassword( datagram, refusal ) )
    {
      if( mp_networkStats != Q_NULLPTR )
        mp_networkStats->noteDiscoveryDatagramOfOtherPassword();
      emit otherPasswordHeard( sender_address, interface_index );
    }
    return;
  }

  switch( kind )
  {
  case DiscoveryDatagramKind::Announce:
    onAnnounceReceived( payload, sender_address, sender_port, interface_index, destination_address );
    break;
  case DiscoveryDatagramKind::Bye:
    onByeReceived( payload );
    break;
  case DiscoveryDatagramKind::NumDiscoveryDatagramKinds:
    break; // unpackDatagram() never returns it
  }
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

bool PresenceAnnouncer::canSign() const noexcept
{
  return mp_signingIdentity != nullptr && mp_signingIdentity->isValid() && m_counter.has_value() && m_e2ePublicKey.size() > 0;
}

void PresenceAnnouncer::service()
{
  if( !m_isStarted )
    return;

  const qint64 now_msecs = m_clock();
  if( canSign() )
  {
    while( const std::optional<SmartAnnounceSchedule::Due> due = m_schedule.takeDue( m_heardPeers ) )
      sendAnnounce( *due );
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteAnnounceSchedule( m_schedule.periodMsecs(), m_heardPeers );
  }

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
  if( !m_lastAnnounceDatagram.isEmpty() )
  {
    for( const PendingAnswer& answer : std::as_const( due_answers ) )
    {
      emit unicastReady( lastAnnounceDatagram( answer.withCircles ), answer.address, answer.port );
      if( mp_networkStats != Q_NULLPTR )
        mp_networkStats->noteBootstrapAnswerSent();
    }
  }

  // One timer for both: whichever is due first.
  qint64 wait_msecs = m_schedule.msecsUntilDue();
  if( next_answer_msecs >= 0 )
    wait_msecs = wait_msecs < 0 ? next_answer_msecs : std::min( wait_msecs, next_answer_msecs );
  if( wait_msecs < 0 )
    m_dueTimer.stop();
  else
    m_dueTimer.start( static_cast<int>( std::min<qint64>( wait_msecs, std::numeric_limits<int>::max() ) ) );
}

void PresenceAnnouncer::sendAnnounce( const SmartAnnounceSchedule::Due& due )
{
  AnnouncePayload announce;
  announce.setUuid( m_localUuid );
  announce.setListenPort( m_listenPort );
  announce.setDisplayName( m_localAnnounce.displayName );
  announce.setE2EPublicKey( m_e2ePublicKey );
  announce.setNodeClass( m_localAnnounce.nodeClass );
  announce.setProfileVersion( m_localAnnounce.profileVersion );
  announce.setAvatarVersion( m_localAnnounce.avatarVersion );
  announce.setValiditySecs( due.validitySecs );
  announce.setNewHere( due.newHere );
  // **Two variants when we have circles**: without them for every network
  // where circles do not count, with them for the Private ones and a VPN
  // (CircleNetworkRule) -- circles organise offices, they are not for
  // airports. **The one with circles takes the later counter**: a receiver
  // on both networks drops whichever arrives second, and only the one
  // without circles can be the loser.
  const auto framed = [ this, &announce ]() -> QByteArray
  {
    announce.setCounter( m_counter->next() );
    if( !announce.sign( *mp_signingIdentity ) )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "could not sign its Announce -- not sent";
      return QByteArray();
    }
    const QByteArray datagram = NetworkDiscoveryProtocol::packDatagram( DiscoveryDatagramKind::Announce, announce.toByteArray(), m_key );
    if( datagram.isEmpty() )
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "could not frame its Announce -- not sent";
    return datagram;
  };
  const QByteArray datagram = framed();
  if( datagram.isEmpty() )
    return;
  QByteArray with_circles;
  if( !m_localAnnounce.circles.isEmpty() )
  {
    announce.setCircles( m_localAnnounce.circles );
    with_circles = framed();
    if( with_circles.isEmpty() )
      return;
  }

  m_lastAnnounceDatagram = datagram;
  m_lastAnnounceWithCircles = with_circles;
  emit datagramReady( datagram, with_circles );
  if( mp_networkStats != Q_NULLPTR )
    mp_networkStats->noteAnnounceSent();
  if( due.newHere )
    emit newHereAnnounced();
}

QByteArray PresenceAnnouncer::buildBye()
{
  ByePayload bye( m_localUuid, m_counter->next() );
  if( !bye.sign( *mp_signingIdentity ) )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "could not sign its Bye -- not sent";
    return {};
  }
  return NetworkDiscoveryProtocol::packDatagram( DiscoveryDatagramKind::Bye, bye.toByteArray(), m_key );
}

void PresenceAnnouncer::onAnnounceReceived( const QByteArray& payload, const QHostAddress& sender_address, quint16 sender_port, int interface_index,
                                            const QHostAddress& destination_address )
{
  bool decoded = false;
  const AnnouncePayload announce = AnnouncePayload::fromByteArray( payload, &decoded );
  if( !decoded || !announce.isWellFormed() )
  {
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteDiscoveryDatagramDropped();
    return;
  }

  if( announce.uuid() == m_localUuid )
  {
    onOwnUuidAnnounced( announce, sender_address );
    return;
  }

  const QByteArray& signing_key = announce.signingPublicKey();
  if( m_memory.isStale( announce.uuid(), signing_key, announce.counter() ) )
  {
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteAnnounceStale();
    return;
  }

  // **A known pair is always verified**: a budget or a "failed once this
  // tick" mark on it would let one forged datagram per tick, carrying the
  // victim's public uuid and key, shadow the victim's real renewals.
  const bool known_pair = m_memory.isKnown( announce.uuid(), signing_key );
  if( !known_pair && !spendVerify() )
  {
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteAnnounceRejected();
    return;
  }

  if( !announce.verifySelf() )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "drops an Announce whose signature does not verify, from" << qPrintable( sender_address.toString() );
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteAnnounceRejected();
    return;
  }

  const qint64 now_msecs = m_clock();
  const DiscoveryPeerMemory::Heard heard = m_memory.noteAnnounce( announce.uuid(), signing_key, announce.counter(), interface_index, announce.validitySecs(),
                                                                  now_msecs, m_config.validityMinSecs, m_config.validityMaxSecs );
  if( mp_networkStats != Q_NULLPTR )
    mp_networkStats->noteAnnounceHeard();

  // Heard where circles do not count: in sight whatever either side's circles, and answered without ours.
  const CircleSight::Facts declared{ announce.circles(), announce.nodeClass() };
  const bool circles_count = m_circleNetworkRule.countsOnInterface( interface_index );
  const bool in_sight = !circles_count || CircleSight::inSight( CircleSight::Facts{ m_localAnnounce.circles, m_localAnnounce.nodeClass }, declared );
  const bool came_into_sight = m_memory.noteSight( announce.uuid(), signing_key, declared, in_sight );

  m_unreachedAnswer.noteHeard( announce.uuid(), NetworkAddress( sender_address, announce.listenPort() ), announce.isNewHere(), now_msecs );
  const bool answers_newcomer = SmartAnnounceSchedule::answersNewcomer( announce.isNewHere(), heard );
  // A renewal of a pair our dial never reached: answered too, at most once
  // an interval, so a side whose firewall drops every dial in still hears us.
  const bool answers_unreached = !answers_newcomer && in_sight && m_unreachedAnswer.answersNow( announce.uuid(), now_msecs );
  if( in_sight && ( answers_newcomer || answers_unreached ) && canSign() && m_schedule.isRunning() )
  {
    cancelAnswer( announce.uuid(), signing_key ); // one per pair: a newer start replaces it
    PendingAnswer answer;
    answer.uuid = announce.uuid();
    answer.signingKey = signing_key;
    answer.address = sender_address;
    answer.port = sender_port;
    answer.dueAtMsecs = now_msecs + m_schedule.bootstrapDelayMsecs( answers_newcomer ? m_heardPeers : m_unreachedAnswer.unreachedCount() );
    answer.withCircles = circles_count;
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
    emit peerAnnounced( accepted.address, destination_address, announce.uuid() );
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

  if( bye.uuid() == m_localUuid )
    return;

  // Only a key whose last counter is below the Bye's: a repeat, a replay,
  // or a uuid never heard costs no verify at all.
  const QList<QByteArray> candidate_keys = m_memory.byeCandidateKeys( bye.uuid(), bye.counter() );
  if( candidate_keys.isEmpty() )
  {
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteAnnounceStale();
    return;
  }

  for( const QByteArray& signing_key : candidate_keys )
  {
    if( !spendVerify() )
      break;
    if( !bye.verify( signing_key ) )
      continue;

    m_memory.noteBye( bye.uuid(), signing_key, bye.counter() );
    cancelAnswer( bye.uuid(), signing_key );
    m_unreachedAnswer.forget( bye.uuid() );
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteByeHeard();
    emit byeAccepted( bye.uuid(), bye.counter(), signing_key );
    return;
  }

  if( mp_networkStats != Q_NULLPTR )
    mp_networkStats->noteAnnounceRejected();
}

void PresenceAnnouncer::onOwnUuidAnnounced( const AnnouncePayload& announce, const QHostAddress& sender_address )
{
  // Cheapest first, and the signature last: what passes is signed by our own
  // key with a counter we never sent, so a copy of this installation sent it.
  if( mp_signingIdentity == nullptr || !m_counter.has_value() )
    return;
  if( announce.signingPublicKey() != mp_signingIdentity->publicKey() )
  {
    // Our uuid under another key: anyone can sign with a key of their own, so it only keeps alive what a link told --
    // checked only while that is shown, from its own budget, never the newcomers'.
    if( !m_identityInUseShown || m_otherKeyVerifiesLeftThisTick <= 0 )
      return;
    --m_otherKeyVerifiesLeftThisTick;
    if( announce.verifySelf() )
      emit ownIdentityAnnounced( true, announce.validitySecs() );
    return;
  }
  // **This run's floor, not only what we sent**: before our first Announce
  // (a start waiting for its keys) last() is 0, and an Announce of ours from
  // an earlier run, replayed, would pass; the high half of this run is above
  // every counter an earlier run signed, and below a copy's started later.
  const quint64 ours = std::max( m_counter->last(), static_cast<quint64>( m_counter->high() ) << 32 );
  if( announce.counter() <= ours )
    return; // ours looped back or echoed, a replay of ours from this run or an earlier one, or a copy started before us: that one dials us
  if( !spendVerify() || !announce.verifySelf() )
  {
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteAnnounceRejected();
    return;
  }
  emit ownIdentityAnnounced( false, announce.validitySecs() );
  emit ownUuidHeard( NetworkAddress( sender_address, announce.listenPort() ) );
}

void PresenceAnnouncer::setIdentityInUseShown( bool shown ) noexcept
{
  m_identityInUseShown = shown;
  if( shown )
    m_otherKeyVerifiesLeftThisTick = c_otherKeyVerifiesPerTick; // the first one at once, not at the next tick
}

bool PresenceAnnouncer::spendVerify() noexcept
{
  if( m_verifiesLeftThisTick <= 0 )
    return false;
  --m_verifiesLeftThisTick;
  return true;
}

void PresenceAnnouncer::cancelAnswer( const QUuid& uuid, const QByteArray& signing_key )
{
  m_pendingAnswers.removeIf( [ &uuid, &signing_key ]( const PendingAnswer& answer ) { return answer.uuid == uuid && answer.signingKey == signing_key; } );
}
