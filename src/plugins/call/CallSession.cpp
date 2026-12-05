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

#include "CallSession.h"
#include "AudioClock.h"
#include "AudioPercentile.h"
#include "LiveChannel.h"
#include "CallVoicePayload.h"
#include "PassThroughAudioProcessor.h"
#include "WebRtcAudioProcessor.h"
#include "PluginHostInterface.h"
#include "BoundedThreadStop.h"

#include <QAudioDevice>
#include <QLoggingCategory>
#include <QTimer>

#include <algorithm>


CallSession::CallSession( PluginHostInterface* host, const CallConfig& config, QObject* parent )
 : QObject( parent ),
   mp_host( host ),
   m_config( config ),
   mp_noPathTimer( new QTimer( this ) ),
   mp_statsTimer( new QTimer( this ) ),
   mp_farEndBurstTimer( new QTimer( this ) ),
   m_quality( config ),
   m_bitrate( config ),
   m_packetTime( config )
{
  setObjectName( QStringLiteral( "CallSession" ) );
  mp_noPathTimer->setSingleShot( true );
  mp_noPathTimer->setInterval( m_config.pathLostEndSecs * 1000 );
  connect( mp_noPathTimer, &QTimer::timeout, this, &CallSession::onNoPathTooLong );
  mp_statsTimer->setInterval( m_config.statsIntervalMsecs );
  connect( mp_statsTimer, &QTimer::timeout, this, &CallSession::sendStats );
  mp_farEndBurstTimer->setSingleShot( true );
  mp_farEndBurstTimer->setInterval( m_config.pttBurstIdleMsecs );
  connect( mp_farEndBurstTimer, &QTimer::timeout, this, &CallSession::onFarEndBurstIdle );
}

CallSession::~CallSession()
{
  stopMedia();
}

void CallSession::onStarted( const QList<PluginParticipant>& participants )
{
  for( const PluginParticipant& participant : participants )
  {
    if( participant.userId != mp_host->localUserId() )
      m_farEnd = participant.userId;
  }
  m_started = true;
  m_startedAtMsecs = monotonicMsecs();
  m_channelPath = static_cast<int>( mp_host->pathTo( m_farEnd ).channel ); // what changes later comes through onParticipantPathChanged()
  m_talkWay = SmartCallTalkMode::decide( mp_host->pathTo( m_farEnd ).kind, static_cast<LiveChannelPath>( m_channelPath ), m_farEndHelloReceived, m_pushToTalkChosen );
  (void)m_bitrate.setOverTcp( static_cast<LiveChannelPath>( m_channelPath ) != LiveChannelPath::Udp ); // the engine takes it when made
  sendState( CallControlPayload::Kind::Hello );
  // The channel is opened by the host at the start: without it by the deadline, no audio path.
  mp_noPathTimer->start();
  if( mp_host->liveChannel() != nullptr )
    onLiveChannelReady();
  mp_statsTimer->start();
  qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << "call started with" << qPrintable( m_farEnd.toString( QUuid::WithoutBraces ) );
  emit changed();
}

void CallSession::onDataReceived( const QUuid& from, quint32, const QByteArray& bytes )
{
  if( from != m_farEnd )
    return;
  // Push-to-talk over Bluetooth: the far end's voice, a claim on the floor, then to the media thread's jitter buffer.
  if( CallVoicePayload::looksLikeVoice( bytes ) )
  {
    bool voice_ok = false;
    const CallVoicePayload voice = CallVoicePayload::fromByteArray( bytes, &voice_ok );
    if( voice_ok && !farEndClaimsFloor( voice.burstId ) )
      return; // the burst that lost a collision: never played
    if( mp_engine != nullptr )
      QMetaObject::invokeMethod( mp_engine, [engine = mp_engine, bytes]() { engine->acceptVoiceMessage( bytes ); }, Qt::QueuedConnection );
    if( voice_ok && voice.last )
      farEndReleasesFloor( voice.burstId ); // the playout drains what it holds
    return;
  }
  bool ok = false;
  const CallControlPayload control = CallControlPayload::fromByteArray( bytes, &ok );
  if( !ok )
    return;
  switch( control.kind() )
  {
  case CallControlPayload::Kind::Hello:
    m_farEndProcessor = control.processor();
    // Each side sends at its own frame duration: the receiving side counts in the far end's.
    m_farEndFrameMsecs = control.frameMsecs();
    // The far end is there and reads each frame's duration: it may hear another one than the start.
    m_packetTime.setFarEndFollows();
    if( !m_farEndHelloReceived )
    {
      m_farEndHelloReceived = true; // the far end is there to hear: a Bluetooth path may carry the voice from now on
      updateTalkWay( mp_host->pathTo( m_farEnd ) );
    }
    if( mp_engine != nullptr )
      QMetaObject::invokeMethod( mp_engine, [engine = mp_engine, frame_msecs = m_farEndFrameMsecs]() { engine->setFarEndFrameMsecs( frame_msecs ); },
                                 Qt::QueuedConnection );
    break;
  case CallControlPayload::Kind::Mute:
    m_farEndMuted = control.isOn();
    break;
  case CallControlPayload::Kind::Hold:
    m_farEndOnHold = control.isOn();
    break;
  case CallControlPayload::Kind::Stats:
    m_farEndStats = QVariantMap{ { QStringLiteral( "received" ), control.received() }, { QStringLiteral( "lost" ), control.lost() },
                                 { QStringLiteral( "late" ), control.late() }, { QStringLiteral( "concealed" ), control.concealed() },
                                 { QStringLiteral( "targetMsecs" ), control.targetMsecs() } };
    m_quality.addCounters( SmartCallQuality::Direction::FarEndHeard, monotonicMsecs(), control.received(), control.concealed(), control.targetMsecs() );
    m_quality.judge( monotonicMsecs(), static_cast<LiveChannelPath>( m_channelPath ) == LiveChannelPath::Tcp );
    // The packet time first: while it can still lengthen, a queue lowers no bitrate.
    if( m_packetTime.addStats( monotonicMsecs(), control.received(), control.lost(), control.late(), control.targetMsecs() ) )
      applyPacketTime();
    if( m_bitrate.addStats( monotonicMsecs(), control.received(), control.lost(), control.late(), control.targetMsecs(), !m_packetTime.canLengthen() ) )
      applyEncoderTargets();
    checkEcho( control );
    break;
  case CallControlPayload::Kind::Floor:
    if( control.isTaken() )
      (void)farEndClaimsFloor( control.burstId() );
    else
      farEndReleasesFloor( control.burstId() );
    break;
  case CallControlPayload::Kind::NumKinds:
    break;
  }
  emit changed();
}

void CallSession::onParticipantPresenceChanged( const QUuid&, bool )
{
}

void CallSession::onParticipantPathChanged( const QUuid& participant, const PluginParticipantPath& path )
{
  if( participant != m_farEnd )
    return;
  const LiveChannelPath previous = static_cast<LiveChannelPath>( m_channelPath );
  m_channelPath = static_cast<int>( path.channel );
  if( m_bitrate.setOverTcp( path.channel != LiveChannelPath::Udp ) )
    applyEncoderTargets();
  // From the fallback to the direct path: the frames held up on the way through Core's thread taught the jitter
  // buffer a delay the direct path never needs.
  if( path.channel == LiveChannelPath::Udp && ( previous == LiveChannelPath::Tcp || previous == LiveChannelPath::Probing ) && mp_engine != nullptr )
    QMetaObject::invokeMethod( mp_engine, [engine = mp_engine]() { engine->restartJitterStatistics(); }, Qt::QueuedConnection );
  // No way for the audio to the far end: the call waits pathLostEndSecs, then ends. **The channel, not only the kind**: a
  // Bluetooth link kept when the direct one went still reaches the far end, but the live channel has no way to it.
  updateTalkWay( path );
  emit changed();
}

bool CallSession::carriesAudio( const PluginParticipantPath& path ) const noexcept
{
  return SmartCallTalkMode::decide( path.kind, path.channel, m_farEndHelloReceived, m_pushToTalkChosen ) != SmartCallTalkMode::Way::None;
}

void CallSession::updateTalkWay( const PluginParticipantPath& path )
{
  const SmartCallTalkMode::Way way = SmartCallTalkMode::decide( path.kind, path.channel, m_farEndHelloReceived, m_pushToTalkChosen );
  // No way for the audio to the far end: the call waits pathLostEndSecs, then ends.
  if( way == SmartCallTalkMode::Way::None )
  {
    if( !mp_noPathTimer->isActive() )
      mp_noPathTimer->start();
  }
  else if( mp_engine != nullptr )
  {
    mp_noPathTimer->stop();
  }
  if( way == m_talkWay )
    return;
  const SmartCallTalkMode::Notice notice = SmartCallTalkMode::notice( m_talkWay, way );
  if( notice != SmartCallTalkMode::Notice::None )
  {
    m_talkNotice = notice;
    ++m_talkNotices;
  }
  qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << "talks" << static_cast<int>( way ) << "( was" << static_cast<int>( m_talkWay ) << ")";
  m_talkWay = way;
  // Push-to-talk sends nothing unless held, and the window shows no Mute then: a mute left on would silence every burst.
  if( SmartCallTalkMode::isPushToTalk( way ) && m_muted )
    setMuted( false );
  // A burst under way ends with the old way (the engine sends its last message); the far end's too, which comes again the new way.
  const bool was_talking = m_talking;
  m_talking = false;
  clearFarEndFloor();
  applyTalkWay();
  if( was_talking )
    sendState( CallControlPayload::Kind::Floor );
}

void CallSession::applyTalkWay()
{
  if( mp_engine == nullptr )
    return;
  QMetaObject::invokeMethod( mp_engine, [engine = mp_engine, way = static_cast<int>( m_talkWay )]() { engine->setTalkWay( way ); }, Qt::QueuedConnection );
  applyEncoderTargets(); // a rebuilt encoder takes the adapted numbers again
}

void CallSession::setTalking( bool talking )
{
  if( talking == m_talking || !SmartCallTalkMode::isPushToTalk( m_talkWay ) || m_ended )
    return;
  // The far end's burst is never cut: a press while it holds the floor does nothing, no capture, no Floor message.
  if( talking && m_farEndTalking )
    return;
  m_talking = talking;
  if( talking )
    ++m_burstId;
  if( mp_engine != nullptr )
    QMetaObject::invokeMethod( mp_engine, [engine = mp_engine, talking, burst_id = m_burstId]() { engine->setTalking( talking, burst_id ); },
                               Qt::QueuedConnection );
  // Optimistic: the burst is under way already, the far end hears of it alongside.
  sendState( CallControlPayload::Kind::Floor );
  emit changed();
}

void CallSession::setPushToTalkChosen( bool chosen )
{
  if( chosen == m_pushToTalkChosen || m_ended )
    return;
  m_pushToTalkChosen = chosen;
  qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << ( chosen ? "talks one at a time by choice" : "talks both at once by choice" );
  updateTalkWay( mp_host->pathTo( m_farEnd ) );
  emit changed();
}

QVariantMap CallSession::talkNotice() const
{
  QString notice;
  switch( m_talkNotice )
  {
  case SmartCallTalkMode::Notice::WeakPath: notice = QStringLiteral( "weakPath" ); break;
  case SmartCallTalkMode::Notice::PathBack: notice = QStringLiteral( "pathBack" ); break;
  case SmartCallTalkMode::Notice::None: break;
  }
  return { { QStringLiteral( "count" ), m_talkNotices }, { QStringLiteral( "notice" ), notice } };
}

bool CallSession::isInviter() const
{
  return mp_host->inviterId() == mp_host->localUserId();
}

bool CallSession::farEndClaimsFloor( quint16 burst_id )
{
  if( m_lostFarEndBurstId == static_cast<int>( burst_id ) )
    return false;
  // A straggler of a burst already let go: its last voice message leaves the far end's media thread after its Floor message,
  // and may come after it. Never a claim; heard unless this side talks by now.
  if( m_endedFarEndBurstId == static_cast<int>( burst_id ) )
    return !m_talking;
  if( m_talking )
  {
    // Both pressed before either heard the other: the inviter's burst goes on, the other's is dropped at once.
    if( isInviter() )
    {
      qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << "keeps the floor: the far end's burst" << burst_id << "came while this side's ran";
      m_lostFarEndBurstId = burst_id;
      return false;
    }
    qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << "gives the floor to the inviter: burst" << m_burstId << "dropped";
    m_talking = false;
    if( mp_engine != nullptr )
      QMetaObject::invokeMethod( mp_engine, [engine = mp_engine]() { engine->dropBurst(); }, Qt::QueuedConnection );
    sendState( CallControlPayload::Kind::Floor );
  }
  if( !m_farEndTalking || m_farEndBurstId != burst_id )
  {
    m_farEndTalking = true;
    m_farEndBurstId = burst_id;
    emit changed();
  }
  // Over Bluetooth every voice message passes here, so silence means a lost end. Over the live channel the frames reach the
  // engine alone, which tells their silence (onLiveVoiceStopped()).
  if( m_talkWay == SmartCallTalkMode::Way::PushToTalkData )
    mp_farEndBurstTimer->start();
  return true;
}

void CallSession::farEndReleasesFloor( quint16 burst_id )
{
  m_endedFarEndBurstId = burst_id;
  if( m_farEndTalking && m_farEndBurstId == burst_id )
    clearFarEndFloor();
}

void CallSession::clearFarEndFloor()
{
  mp_farEndBurstTimer->stop();
  if( !m_farEndTalking )
    return;
  m_farEndTalking = false;
  emit changed();
}

void CallSession::onLiveVoiceStopped()
{
  // A far end whose release never lands (its app hung or killed, the link still up) leaves no frame either.
  if( !m_farEndTalking || m_talkWay != SmartCallTalkMode::Way::PushToTalkLive )
    return;
  qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << "frees the floor: no frame of burst" << m_farEndBurstId << "for"
                                    << m_config.pttBurstIdleMsecs << "ms";
  clearFarEndFloor();
}

void CallSession::onFarEndBurstIdle()
{
  qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << "frees the floor: nothing heard of burst" << m_farEndBurstId << "for"
                                    << m_config.pttBurstIdleMsecs << "ms";
  clearFarEndFloor();
}

void CallSession::onDeliveryFailed( quint32 sequence )
{
  if( m_ended )
    return;
  // Only the latest of a kind matters: an older one failing was overtaken already.
  for( auto it = m_stateSequences.cbegin(); it != m_stateSequences.cend(); ++it )
  {
    if( it.value() != sequence )
      continue;
    const CallControlPayload::Kind kind = it.key();
    qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << "sends its state again: control" << static_cast<int>( kind ) << "was not delivered";
    sendState( kind );
    return;
  }
}

void CallSession::checkEcho( const CallControlPayload& stats )
{
  if( m_ended )
    return;
  if( stats.heardFrameMsecs() != m_config.encoder.frameMsecs )
    sendState( CallControlPayload::Kind::Hello );
  if( stats.heardMuted() != m_muted )
    sendState( CallControlPayload::Kind::Mute );
  if( stats.heardOnHold() != m_onHold )
    sendState( CallControlPayload::Kind::Hold );
}

void CallSession::sendState( CallControlPayload::Kind kind )
{
  CallControlPayload payload;
  switch( kind )
  {
  case CallControlPayload::Kind::Hello:
    payload = CallControlPayload::hello( QStringLiteral( "opus" ), m_config.encoder.frameMsecs,
                                         WebRtcAudioProcessor::isWanted( m_config ) ? WebRtcAudioProcessor::libraryName() : PassThroughAudioProcessor().name() );
    break;
  case CallControlPayload::Kind::Mute:
    payload = CallControlPayload::mute( m_muted );
    break;
  case CallControlPayload::Kind::Hold:
    payload = CallControlPayload::hold( m_onHold );
    break;
  case CallControlPayload::Kind::Floor:
    payload = CallControlPayload::floor( m_talking, m_burstId );
    break;
  case CallControlPayload::Kind::Stats:
  case CallControlPayload::Kind::NumKinds:
    return;
  }
  m_stateSequences.insert( kind, mp_host->send( payload.toByteArray(), DeliveryClass::Bounded, c_controlDeadlineMsecs ) );
}

void CallSession::setDeviceFactories( CallMediaEngine::CaptureFactory capture, CallMediaEngine::PlaybackFactory playback )
{
  m_captureFactory = std::move( capture );
  m_playbackFactory = std::move( playback );
}

void CallSession::setDevicePicker( CallMediaEngine::DevicePicker picker )
{
  m_devicePicker = picker ? std::move( picker ) : CallMediaEngine::systemDevicePicker();
}

void CallSession::reopenDevices()
{
  if( mp_engine == nullptr || mp_host == nullptr )
    return;
  const QByteArray microphone_id = mp_host->chosenAudioDeviceId( true );
  const QByteArray speaker_id = mp_host->chosenAudioDeviceId( false );
  qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << "reads the person's devices again";
  QMetaObject::invokeMethod( mp_engine, [engine = mp_engine, microphone_id, speaker_id]() { engine->setChosenDevices( microphone_id, speaker_id ); },
                             Qt::QueuedConnection );
}

void CallSession::onLiveChannelReady()
{
  if( !m_started || mp_engine != nullptr )
    return;
  // The channel is there; the deadline still runs while the far end has no path at all.
  if( carriesAudio( mp_host->pathTo( m_farEnd ) ) )
    mp_noPathTimer->stop();
  startMedia();
}

void CallSession::onLiveChannelClosed()
{
  stopMedia();
}

void CallSession::onLiveFrameReceived( const QUuid&, quint8, quint32, quint32, const QByteArray& )
{
  // Only a frame the channel handed to this thread before the engine became its receiver (one may still be queued here after it):
  // dropped, never pushed into the engine's ring, whose one producer is the channel's thread.
  ++m_framesBeforeReceiver;
}

void CallSession::onSuspended()
{
  // A live mode is never suspended; nothing to keep.
}

void CallSession::onEnded( PluginSessionControlPayload::Reason reason )
{
  m_ended = true;
  m_endedAtMsecs = monotonicMsecs();
  mp_noPathTimer->stop();
  mp_statsTimer->stop();
  mp_farEndBurstTimer->stop();
  stopMedia();
  qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << "call ended:" << static_cast<int>( reason );
  emit changed();
}

QObject* CallSession::stateObject()
{
  return this;
}

QString CallSession::state() const
{
  if( m_ended )
    return QStringLiteral( "ended" );
  return mp_engine != nullptr ? QStringLiteral( "active" ) : QStringLiteral( "starting" );
}

QString CallSession::path() const
{
  switch( static_cast<LiveChannelPath>( m_channelPath ) )
  {
  case LiveChannelPath::Udp: return QStringLiteral( "udp" );
  case LiveChannelPath::Tcp: return QStringLiteral( "tcp" );
  case LiveChannelPath::Probing: return QStringLiteral( "probing" );
  case LiveChannelPath::None:
  case LiveChannelPath::NumLiveChannelPaths: break;
  }
  return QStringLiteral( "none" );
}

qint64 CallSession::durationMsecs() const
{
  if( !m_started )
    return 0;
  return ( m_ended ? m_endedAtMsecs : monotonicMsecs() ) - m_startedAtMsecs;
}

QVariantMap CallSession::stats() const
{
  QVariantMap map = m_engineStats;
  map.insert( QStringLiteral( "framesBeforeReceiver" ), m_framesBeforeReceiver );
  if( !m_coreLagMsecs.isEmpty() )
  {
    map.insert( QStringLiteral( "coreLagP50Msecs" ), audioPercentile( m_coreLagMsecs, 50 ) );
    map.insert( QStringLiteral( "coreLagP99Msecs" ), audioPercentile( m_coreLagMsecs, 99 ) );
    map.insert( QStringLiteral( "coreLagMaxMsecs" ), *std::max_element( m_coreLagMsecs.cbegin(), m_coreLagMsecs.cend() ) );
  }
  return map;
}

void CallSession::setMuted( bool muted )
{
  if( m_muted == muted )
    return;
  m_muted = muted;
  if( mp_engine != nullptr )
    QMetaObject::invokeMethod( mp_engine, [engine = mp_engine, muted]() { engine->setMuted( muted ); }, Qt::QueuedConnection );
  sendState( CallControlPayload::Kind::Mute );
  emit changed();
  mp_host->notifyMutedChanged(); // BeeBEEP's bar follows a mute from the call's own screen
}

void CallSession::setOnHold( bool on_hold )
{
  if( m_onHold == on_hold )
    return;
  m_onHold = on_hold;
  if( mp_engine != nullptr )
    QMetaObject::invokeMethod( mp_engine, [engine = mp_engine, on_hold]() { engine->setOnHold( on_hold ); }, Qt::QueuedConnection );
  sendState( CallControlPayload::Kind::Hold );
  emit changed();
}

void CallSession::hangUp()
{
  endLater( PluginSessionControlPayload::Reason::Ended );
}

void CallSession::endLater( PluginSessionControlPayload::Reason reason )
{
  // Never from inside a call into this object (a button of the screen, one of its own timers):
  // the host deletes the session when it ends.
  QMetaObject::invokeMethod( this, [this, reason]() {
    if( !m_ended )
      mp_host->end( reason );
  }, Qt::QueuedConnection );
}

void CallSession::startMedia()
{
  mp_engine = new CallMediaEngine( configWithRememberedBuffers() );
  mp_engine->setDeviceFactories( m_captureFactory, m_playbackFactory );
  mp_engine->setDevicePicker( m_devicePicker );
  mp_engine->setFarEnd( m_farEnd );
  mp_mediaThread = std::make_unique<QThread>();
  mp_mediaThread->setObjectName( QStringLiteral( "CallMediaThread" ) );
  mp_engine->moveToThread( mp_mediaThread.get() );
  connect( mp_mediaThread.get(), &QThread::finished, mp_engine, &QObject::deleteLater );
  connect( mp_engine, &CallMediaEngine::statsReady, this, &CallSession::onStatsReady );
  // Push-to-talk over Bluetooth: each message of a burst leaves as the plugin's data, once, never retried.
  connect( mp_engine, &CallMediaEngine::voiceMessageReady, this, [this]( const QByteArray& bytes ) {
    if( !m_ended )
      (void)mp_host->send( bytes, DeliveryClass::Fresh );
  } );
  connect( mp_engine, &CallMediaEngine::failed, this, &CallSession::onEngineFailed );
  connect( mp_engine, &CallMediaEngine::deviceLost, this, &CallSession::onDeviceLost );
  connect( mp_engine, &CallMediaEngine::liveVoiceStopped, this, &CallSession::onLiveVoiceStopped );
  connect( mp_engine, &CallMediaEngine::deviceBufferLearned, this, &CallSession::onDeviceBufferLearned );
  // Audio on time before anything else of this process: the devices underrun otherwise.
  mp_mediaThread->start( QThread::TimeCriticalPriority );
#ifndef QT_NO_DEBUG
  // A measured call (the synthetic devices, a Debug build like the engine's) also times this thread's event loop: how long a frame
  // arriving on Core's thread could wait before it is read. 100 wake-ups a second, never in a real call.
  if( m_config.audioBackend == QLatin1String( "synthetic" ) )
  {
    mp_coreLagTimer = new QTimer( this );
    mp_coreLagTimer->setSingleShot( true );
    mp_coreLagTimer->setTimerType( Qt::PreciseTimer );
    connect( mp_coreLagTimer, &QTimer::timeout, this, [this]() {
      const double now = monotonicMsecsPrecise();
      m_coreLagMsecs.append( std::max( 0.0, now - m_coreLagDueMsecs ) );
      if( m_coreLagMsecs.size() > c_maxCoreLagSamples )
        m_coreLagMsecs.removeFirst();
      m_coreLagDueMsecs = now + c_coreLagSampleMsecs;
      mp_coreLagTimer->start( c_coreLagSampleMsecs );
    } );
    m_coreLagDueMsecs = monotonicMsecsPrecise() + c_coreLagSampleMsecs;
    mp_coreLagTimer->start( c_coreLagSampleMsecs );
  }
#endif
  const bool muted = m_muted;
  const bool on_hold = m_onHold;
  const int far_frame_msecs = m_farEndFrameMsecs;
  // The person's microphone and speaker, BeeBEEP's own setting: read here, on the host's thread, for the engine's first start.
  const QByteArray microphone_id = mp_host->chosenAudioDeviceId( true );
  const QByteArray speaker_id = mp_host->chosenAudioDeviceId( false );
  mp_channel = mp_host->liveChannel();
  // The voice leaves from the media thread itself; the far end's reaches the engine on the channel's own thread, never through this
  // one -- the engine becomes the receiver from its own thread once started.
  QMetaObject::invokeMethod( mp_engine, [engine = mp_engine, channel = mp_channel, muted, on_hold, far_frame_msecs, microphone_id, speaker_id]() {
    engine->setChannel( channel );
    engine->setFarEndFrameMsecs( far_frame_msecs );
    engine->setChosenDevices( microphone_id, speaker_id );
    engine->start();
    engine->setMuted( muted );
    engine->setOnHold( on_hold );
  }, Qt::QueuedConnection );
  applyEncoderTargets(); // what the path already decided, before the first frame
  applyPacketTime();
  applyTalkWay();
  emit changed();
}

void CallSession::applyEncoderTargets()
{
  if( mp_engine == nullptr )
    return;
  QMetaObject::invokeMethod( mp_engine, [engine = mp_engine, bitrate_bps = m_bitrate.bitrateBps(), loss_percent = m_bitrate.lossPercent()]() {
    engine->setEncoderTargets( bitrate_bps, loss_percent );
  }, Qt::QueuedConnection );
}

void CallSession::applyPacketTime()
{
  if( mp_engine == nullptr )
    return;
  QMetaObject::invokeMethod( mp_engine, [engine = mp_engine, packet_msecs = m_packetTime.packetMsecs()]() { engine->setPacketMsecs( packet_msecs ); },
                             Qt::QueuedConnection );
}

void CallSession::stopMedia()
{
  if( mp_coreLagTimer != nullptr )
    mp_coreLagTimer->stop();
  if( mp_engine == nullptr )
    return;
  // On the engine's thread, after its queued start: once this returns no frame reaches the engine and it sends none. Then the thread
  // ends and deletes it.
  // **Within a deadline**: a device stuck on the media thread must not stop this thread -- Core's -- for good.
  const bool stopped = BoundedThreadStop::runOnThreadWithin( mp_engine, [engine = mp_engine]() {
    engine->stop();
    engine->setChannel( nullptr );
  }, c_mediaStopMsecs );
  if( !stopped )
  {
    // What the engine left running could still reach of this session, cut before it is left: the channel, both ways.
    // Its signals go with this object; its device factories and picker are its own copies.
    mp_engine->abandonChannel();
    if( mp_channel != nullptr )
      mp_channel->setFrameReceiver( nullptr );
  }
  mp_channel = nullptr;
  if( BoundedThreadStop::stopWithin( mp_mediaThread, stopped ? c_mediaStopMsecs : 0, mp_host->logCategory(), "CallSession" ) == BoundedThreadStop::Outcome::LeftRunning )
    mp_host->noteThreadLeftRunning();
  mp_engine = nullptr;
}

void CallSession::onStatsReady( const QVariantMap& stats )
{
  // The far end's mute and hold are its control messages' word alone; the frames' flags stay in the statistics.
  m_engineStats = stats;
  m_quality.addCounters( SmartCallQuality::Direction::Heard, monotonicMsecs(), stats.value( QStringLiteral( "framesReceived" ) ).toLongLong(),
                         stats.value( QStringLiteral( "framesConcealed" ) ).toLongLong(), stats.value( QStringLiteral( "jitterTargetMsecs" ) ).toInt() );
  m_quality.judge( monotonicMsecs(), static_cast<LiveChannelPath>( m_channelPath ) == LiveChannelPath::Tcp );
  emit changed();
}

void CallSession::onEngineFailed( CallMediaEngine::Failure failure, const QString& reason )
{
  qCWarning( mp_host->logCategory() ) << qPrintable( objectName() ) << "ends the call:" << qPrintable( reason );
  // Both people read it: the microphone is the one failure a person can fix (connect one), anything else an error.
  endLater( failure == CallMediaEngine::Failure::Microphone ? PluginSessionControlPayload::Reason::NoMicrophone : PluginSessionControlPayload::Reason::Error );
}

CallConfig CallSession::configWithRememberedBuffers() const
{
  CallConfig config = m_config;
  if( config.audioBackend != QLatin1String( "qt" ) || mp_host == nullptr )
    return config;
  // The devices the engine opens (the person's, else the system's default): a buffer that worked on one before is where it starts.
  const auto remembered = [this]( bool microphone, const QByteArray& device_id, int configured ) {
    if( device_id.isEmpty() )
      return configured;
    bool ok = false;
    const int msecs = mp_host->setting( CallConfig::deviceBufferKey( microphone, device_id ), configured ).toInt( &ok );
    return ok ? std::clamp( std::max( msecs, configured ), configured, CallConfig::c_maxDeviceBufferMsecs ) : configured;
  };
  config.captureBufferMsecs = remembered( true, m_devicePicker( true, mp_host->chosenAudioDeviceId( true ) ), config.captureBufferMsecs );
  config.playbackBufferMsecs = remembered( false, m_devicePicker( false, mp_host->chosenAudioDeviceId( false ) ), config.playbackBufferMsecs );
  if( config.captureBufferMsecs != m_config.captureBufferMsecs || config.playbackBufferMsecs != m_config.playbackBufferMsecs )
    qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << "starts the microphone at" << config.captureBufferMsecs << "ms and the speaker at"
                                      << config.playbackBufferMsecs << "ms: what worked on these devices before";
  return config;
}

void CallSession::onDeviceBufferLearned( bool microphone, const QByteArray& device_id, int buffer_msecs )
{
  if( mp_host != nullptr )
    mp_host->setSetting( CallConfig::deviceBufferKey( microphone, device_id ), buffer_msecs );
}

void CallSession::onDeviceLost( const QString& device, const QString& reason )
{
  qCWarning( mp_host->logCategory() ) << qPrintable( objectName() ) << "lost the" << qPrintable( device ) << "(" << qPrintable( reason ) << ") -- on the system's default now";
  m_deviceLost = device;
  ++m_deviceLosses;
  emit changed();
}

void CallSession::onNoPathTooLong()
{
  qCWarning( mp_host->logCategory() ) << qPrintable( objectName() ) << "ends the call: no audio path for" << m_config.pathLostEndSecs << "s";
  endLater( PluginSessionControlPayload::Reason::Error );
}

void CallSession::sendStats()
{
  const QVariantMap& stats = m_engineStats;
  const quint32 received = stats.value( QStringLiteral( "framesReceived" ) ).toUInt();
  const quint32 concealed = stats.value( QStringLiteral( "framesConcealed" ) ).toUInt();
  const quint32 recovered = stats.value( QStringLiteral( "framesRecovered" ) ).toUInt();
  const quint32 late = stats.value( QStringLiteral( "framesLate" ) ).toUInt();
  const quint16 target = static_cast<quint16>( stats.value( QStringLiteral( "jitterTargetMsecs" ) ).toUInt() );
  // What this side heard of the far end rides along: its Hello's frame duration, its mute, its hold (checkEcho() there).
  const CallControlPayload payload = CallControlPayload::stats( received, concealed + recovered, late, concealed, target )
                                       .withEcho( m_farEndFrameMsecs, m_farEndMuted, m_farEndOnHold );
  mp_host->send( payload.toByteArray(), DeliveryClass::Fresh );
}
