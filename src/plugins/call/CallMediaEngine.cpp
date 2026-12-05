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

#include "CallMediaEngine.h"
#include "AudioClock.h"
#include "AudioDeviceChoice.h"
#include "AudioPercentile.h"
#include "AudioPipelineFormat.h"
#include "AudioPlayout.h"
#include "AudioReceivePipeline.h"
#include "AudioSendPipeline.h"
#include "AudioMediaFrame.h"
#include "CallVoicePayload.h"
#include "LiveChannel.h"
#include "PassThroughAudioProcessor.h"
#include "QtAudioCaptureBackend.h"
#include "QtAudioPlaybackBackend.h"
#include "SmartCallTalkMode.h"
#include "SyntheticAudioSink.h"
#include "SyntheticAudioSource.h"
#include "SyntheticEchoPath.h"
#include "WebRtcAudioProcessor.h"

#include <QAudioDevice>
#include <QLoggingCategory>
#include <QThread>
#include <QTimer>
#include <QVariantList>

#include <algorithm>

namespace
{

Q_LOGGING_CATEGORY( lcCallMedia, "beebeep.plugins.call" )


QVariantList toVariantList( const QList<double>& values )
{
  QVariantList list;
  list.reserve( values.size() );
  for( double value : values )
    list.append( value );
  return list;
}

} // namespace

CallMediaEngine::CallMediaEngine( const CallConfig& config, QObject* parent )
 : QObject( parent ),
   m_config( config ),
   m_speakerBuffer( config.adaptiveBufferWindowMsecs, config.adaptiveBufferBelowPercent, CallConfig::c_maxDeviceBufferMsecs,
                    config.adaptiveBufferFirstWindowMsecs, config.adaptiveBufferMinDeliveries,
                    config.adaptiveBufferBurstGapMsecs ),
   m_microphoneBuffer( config.adaptiveBufferWindowMsecs, config.adaptiveBufferBelowPercent, CallConfig::c_maxDeviceBufferMsecs,
                       config.adaptiveBufferFirstWindowMsecs, config.adaptiveBufferMinDeliveries,
                       config.adaptiveBufferBurstGapMsecs )
{
  setObjectName( QStringLiteral( "CallMediaEngine" ) );
}

CallMediaEngine::~CallMediaEngine()
{
  stop();
}

void CallMediaEngine::setDeviceFactories( CaptureFactory capture, PlaybackFactory playback )
{
  m_captureFactory = std::move( capture );
  m_playbackFactory = std::move( playback );
}

CallMediaEngine::DevicePicker CallMediaEngine::systemDevicePicker()
{
  return []( bool microphone, const QByteArray& chosen_id ) {
    return AudioDeviceChoice::resolveId( microphone ? QAudioDevice::Input : QAudioDevice::Output, chosen_id, AudioDeviceChoice::Use::Voice ).id();
  };
}

void CallMediaEngine::setDevicePicker( DevicePicker picker )
{
  m_devicePicker = std::move( picker );
}

QByteArray CallMediaEngine::pickedDeviceId( bool microphone ) const
{
  const QByteArray& chosen = microphone ? m_chosenMicrophoneId : m_chosenSpeakerId;
  return m_devicePicker ? m_devicePicker( microphone, chosen ) : systemDevicePicker()( microphone, chosen );
}

void CallMediaEngine::setChosenDevices( const QByteArray& microphone_id, const QByteArray& speaker_id )
{
  m_chosenMicrophoneId = microphone_id;
  m_chosenSpeakerId = speaker_id;
  if( !m_running )
    return;
  // During the call: a direction whose device is another now starts again on it, at once.
  for( const bool microphone : { true, false } )
  {
    const QByteArray opened = microphone ? mp_capture->deviceId() : mp_playback->deviceId();
    if( pickedDeviceId( microphone ) == opened )
      continue;
    const QString device = microphone ? QStringLiteral( "microphone" ) : QStringLiteral( "speaker" );
    qCInfo( lcCallMedia ) << qPrintable( objectName() ) << "moves the" << qPrintable( device ) << "to the device chosen now";
    if( microphone )
      mp_capture->stop();
    else
      mp_playback->stop();
    const bool started = microphone ? startCapture() : startPlayback();
    updateStreamDelay();
    if( !started )
    {
      const QString why = microphone ? mp_capture->errorString() : mp_playback->errorString();
      qCWarning( lcCallMedia ) << qPrintable( objectName() ) << "cannot start the chosen" << qPrintable( device ) << ":" << qPrintable( why );
      emit failed( microphone ? Failure::Microphone : Failure::Other, QStringLiteral( "the %1 chosen during the call did not start: %2" ).arg( device, why ) );
      return;
    }
  }
}

void CallMediaEngine::start()
{
  if( m_running )
    return;
  bool synthetic = m_config.audioBackend == QLatin1String( "synthetic" );
#ifdef QT_NO_DEBUG
  if( synthetic )
  {
    // A release build takes no synthetic devices: a call is always a real one there.
    qCWarning( lcCallMedia ) << qPrintable( objectName() ) << "ignores audioBackend=synthetic in a release build";
    synthetic = false;
  }
#endif
  mp_processor.reset();
  if( WebRtcAudioProcessor::isWanted( m_config ) )
  {
    auto processor = std::make_unique<WebRtcAudioProcessor>( m_config );
    if( processor->isValid() )
      mp_processor = std::move( processor );
  }
  if( !mp_processor )
    mp_processor = std::make_unique<PassThroughAudioProcessor>();
  updateStreamDelay();
  mp_sender = std::make_unique<AudioSendPipeline>( encoderConfigForWay(), mp_processor.get(), this );
  mp_receiver = std::make_unique<AudioReceivePipeline>( jitterConfigForWay(), m_config.decoderComplexity, mp_processor.get() );
  if( !mp_sender->isValid() || !mp_receiver->isValid() )
  {
    emit failed( Failure::Other, QStringLiteral( "the Opus codec could not start" ) );
    return;
  }
  if( m_captureFactory && m_playbackFactory )
  {
    mp_capture = m_captureFactory();
    mp_playback = m_playbackFactory();
  }
  else if( synthetic )
  {
    auto source = std::make_unique<SyntheticAudioSource>( AudioPipelineFormat::c_chunkMsecs, m_config.markIntervalMsecs );
    auto sink = std::make_unique<SyntheticAudioSink>( AudioPipelineFormat::c_chunkMsecs, m_config.playbackBufferMsecs );
    sink->setPullFrames( m_config.syntheticPullFrames );
    source->setDeliveryFrames( m_config.syntheticCaptureFrames );
    source->setTalk( static_cast<float>( m_config.syntheticTalkDbfs ) );
    source->setTalkTurns( m_config.syntheticTalkTurn, m_config.syntheticTalkTurnMsecs, m_config.syntheticTalkOverlapMsecs );
    if( m_config.syntheticEchoMsecs > 0 || m_config.syntheticHumDbfs > SyntheticEchoPath::c_offDbfs
        || m_config.syntheticNoiseDbfs > SyntheticEchoPath::c_offDbfs )
    {
      // A room without headphones: the speaker heard by the microphone, with a hum and noise.
      auto room = std::make_shared<SyntheticEchoPath>( m_config.syntheticEchoMsecs, m_config.syntheticEchoGainDb, m_config.syntheticHumDbfs,
                                                       m_config.syntheticNoiseDbfs );
      source->setEchoPath( room );
      sink->setEchoPath( room );
    }
    mp_syntheticSource = source.get();
    mp_syntheticSink = sink.get();
    mp_capture = std::move( source );
    mp_playback = std::move( sink );
  }
  else
  {
    mp_capture = std::make_unique<QtAudioCaptureBackend>( QAudioDevice(), m_config.captureBufferMsecs );
    mp_playback = std::make_unique<QtAudioPlaybackBackend>( QAudioDevice(), m_config.playbackBufferMsecs );
  }
  // Each start asks which device: the person's choice while connected, else the system's default -- a restart after a loss too.
  mp_capture->setDeviceChooser( [this]() { return pickedDeviceId( true ); } );
  mp_playback->setDeviceChooser( [this]() { return pickedDeviceId( false ); } );
  // A device unplugged mid-call: told on this thread, acted on at the next turn -- never inside the device's own signal.
  mp_capture->setStoppedHandler( [this]( const QString& reason ) {
    QMetaObject::invokeMethod( this, [this, reason]() { onDeviceStopped( true, reason ); }, Qt::QueuedConnection );
  } );
  mp_playback->setStoppedHandler( [this]( const QString& reason ) {
    QMetaObject::invokeMethod( this, [this, reason]() { onDeviceStopped( false, reason ); }, Qt::QueuedConnection );
  } );
  // The playout's tick first, so the speaker's first pull finds what it has written; the far end's frames drained at each tick too.
#ifndef QT_NO_DEBUG
  m_measureLag = m_config.measureMediaLag || synthetic;
#endif
  mp_playout = std::make_unique<AudioPlayout>( m_config.playout );
  mp_playout->setPullObserver( [this]( double at_msecs, int frames ) { m_speakerBuffer.noteDelivery( at_msecs, frames ); } ); // judged by its pulls too
  mp_playout->start( [this]( std::span<float> samples ) {
    const double started = m_measureLag ? monotonicMsecsPrecise() : 0.0;
    drainInbox();
    mp_receiver->fill( samples );
    if( m_measureLag )
      noteSample( m_playoutBusyMsecs, monotonicMsecsPrecise() - started );
  } );
  if( !startPlayback() )
  {
    emit failed( Failure::Other, QStringLiteral( "the speaker could not start: %1" ).arg( mp_playback->errorString() ) );
    return;
  }
  if( !startCapture() )
  {
    emit failed( Failure::Microphone, QStringLiteral( "the microphone could not start: %1" ).arg( mp_capture->errorString() ) );
    return;
  }
  mp_statsTimer = new QTimer( this );
  mp_statsTimer->setInterval( c_statsIntervalMsecs );
  connect( mp_statsTimer, &QTimer::timeout, this, &CallMediaEngine::adaptDeviceBuffers );
  connect( mp_statsTimer, &QTimer::timeout, this, &CallMediaEngine::reportStats );
  mp_statsTimer->start();
  mp_liveVoiceIdleTimer = new QTimer( this );
  mp_liveVoiceIdleTimer->setSingleShot( true );
  mp_liveVoiceIdleTimer->setInterval( m_config.pttBurstIdleMsecs );
  connect( mp_liveVoiceIdleTimer, &QTimer::timeout, this, &CallMediaEngine::liveVoiceStopped );
  if( m_measureLag )
  {
    // A measured call times its own thread too: 100 wake-ups a second, never in a release build.
    mp_lagTimer = new QTimer( this );
    mp_lagTimer->setSingleShot( true );
    mp_lagTimer->setTimerType( Qt::PreciseTimer );
    connect( mp_lagTimer, &QTimer::timeout, this, &CallMediaEngine::sampleMediaLag );
    m_lagDueMsecs = monotonicMsecsPrecise() + c_mediaLagSampleMsecs;
    mp_lagTimer->start( c_mediaLagSampleMsecs );
  }
  m_running = true;
  // Only now, from this thread: the frames that arrived before the speaker could play them were never wanted, and the channel's
  // thread is the ring's only producer from the first frame on.
  bool refused = false;
  (void)withChannel( [ this, &refused ]( LiveChannel& channel ) { refused = !channel.setFrameReceiver( this ); } );
  if( refused )
    qCWarning( lcCallMedia ) << qPrintable( objectName() ) << "is refused as the live channel's frame receiver: the channel is closed";
  qCDebug( lcCallMedia ) << qPrintable( objectName() ) << "started:" << ( synthetic ? "synthetic devices" : "Qt Multimedia devices" ) << m_config.encoder.bitrateBps
                         << "bit/s," << m_config.encoder.frameMsecs << "ms frames";
}

void CallMediaEngine::stop()
{
  // No frame reaches the ring once this returns: the channel waits for a callback in progress.
  (void)withChannel( []( LiveChannel& channel ) { channel.setFrameReceiver( nullptr ); } );
  if( mp_capture )
    mp_capture->stop();
  if( mp_playback )
    mp_playback->stop();
  if( mp_playout )
    mp_playout->stop();
  if( m_running )
    reportStats();
  m_running = false;
  if( mp_statsTimer )
    mp_statsTimer->stop();
  if( mp_lagTimer )
    mp_lagTimer->stop();
  if( mp_liveVoiceIdleTimer )
    mp_liveVoiceIdleTimer->stop();
  m_capturePending.clear();
  m_capturePendingRead = 0;
}

bool CallMediaEngine::startCapture()
{
  m_capturedFrames = 0;
  m_largestCaptureFrames = 0;
  m_captureBatchFrames.clear();
  const bool started = mp_capture->start( [this]( std::span<const float> samples ) {
    m_capturedFrames += static_cast<qint64>( samples.size() );
    m_largestCaptureFrames = std::max( m_largestCaptureFrames, static_cast<int>( samples.size() ) );
    m_microphoneBuffer.noteDelivery( monotonicMsecsPrecise(), static_cast<int>( samples.size() ) ); // judged by its deliveries too
    noteSample( m_captureBatchFrames, static_cast<double>( samples.size() ) );
    m_capturePending.insert( m_capturePending.end(), samples.begin(), samples.end() );
    // The first piece at once; with one already posted, this delivery waits behind it.
    if( !m_capturePiecePosted )
      processCapturePiece();
  } );
  if( !started )
    return false;
  m_microphoneBuffer.started( monotonicMsecsPrecise(), m_config.captureBufferMsecs );
  // Another microphone (chosen, or the default after a loss) has another sound: what the processor learnt of the old one goes.
  const QByteArray opened = mp_capture->deviceId();
  if( m_captureDeviceOpened && opened != m_captureDeviceId )
  {
    qCInfo( lcCallMedia ) << qPrintable( objectName() ) << "hears another microphone: its sound is judged again";
    mp_processor->captureDeviceChanged();
  }
  m_captureDeviceOpened = true;
  m_captureDeviceId = opened;
  return true;
}

bool CallMediaEngine::startPlayback()
{
  // The speaker drains the playout's ring at its own pace; a device started again starts unprimed.
  AudioPlaybackBackendInterface::SamplesFiller filler = mp_playout->deviceFiller();
  if( m_measureLag )
  {
    // Which thread the speaker pulls on, once: on this one its pulls take this thread's time too.
    m_speakerPullsHere = -1;
    filler = [this, filler = std::move( filler )]( std::span<float> samples ) {
      int unknown = -1;
      m_speakerPullsHere.compare_exchange_strong( unknown, QThread::currentThread() == thread() ? 1 : 0 );
      filler( samples );
    };
  }
  const bool started = mp_playback->start( std::move( filler ) );
  if( started )
    m_speakerBuffer.started( monotonicMsecsPrecise(), m_config.playbackBufferMsecs );
  return started;
}

void CallMediaEngine::processCapturePiece()
{
  if( !mp_sender || m_capturePendingRead >= m_capturePending.size() )
    return;
  const double begun = m_measureLag ? monotonicMsecsPrecise() : 0.0;
  const size_t taken = std::min( m_capturePending.size() - m_capturePendingRead, static_cast<size_t>( AudioPipelineFormat::c_chunkFrames ) );
  mp_sender->pushCaptured( std::span<const float>( m_capturePending.data() + m_capturePendingRead, taken ) );
  m_capturePendingRead += taken;
  if( m_measureLag )
    noteSample( m_captureBusyMsecs, monotonicMsecsPrecise() - begun );
  if( m_capturePendingRead >= m_capturePending.size() )
  {
    m_capturePending.clear();
    m_capturePendingRead = 0;
    return;
  }
  if( m_capturePendingRead > m_capturePending.size() / 2 )
  {
    // Deliveries arriving while pieces are left: what was taken goes, so the buffer holds only what waits.
    m_capturePending.erase( m_capturePending.begin(), m_capturePending.begin() + static_cast<std::ptrdiff_t>( m_capturePendingRead ) );
    m_capturePendingRead = 0;
  }
  // **Deliberately one piece per turn of the event loop**: a sound server's quantum of 170 ms taken in one go held this
  // thread for its whole processing, and the far end's frames waited behind it; posted, a drain or a tick runs between.
  m_capturePiecePosted = true;
  QMetaObject::invokeMethod( this, &CallMediaEngine::onCapturePiecePosted, Qt::QueuedConnection );
}

void CallMediaEngine::onCapturePiecePosted()
{
  m_capturePiecePosted = false;
  processCapturePiece();
}

void CallMediaEngine::sampleMediaLag()
{
  const double now = monotonicMsecsPrecise();
  noteSample( m_mediaLagMsecs, std::max( 0.0, now - m_lagDueMsecs ) );
  m_lagDueMsecs = now + c_mediaLagSampleMsecs;
  mp_lagTimer->start( c_mediaLagSampleMsecs );
}

void CallMediaEngine::adaptDeviceBuffers()
{
  if( !m_running || !m_config.adaptiveBuffer )
    return;
  const double now = monotonicMsecsPrecise();
  if( const int grown = m_speakerBuffer.grownBufferMsecs( now, mp_playout->devicePulledFrames(), mp_playout->deviceLargestPullFrames() ); grown > 0 )
    growDeviceBuffer( false, grown, m_speakerBuffer.lastRatePercent() );
  if( !m_running )
    return;
  if( const int grown = m_microphoneBuffer.grownBufferMsecs( now, m_capturedFrames, m_largestCaptureFrames ); grown > 0 )
    growDeviceBuffer( true, grown, m_microphoneBuffer.lastRatePercent() );
}

void CallMediaEngine::growDeviceBuffer( bool microphone, int buffer_msecs, double rate_percent )
{
  const QString device = microphone ? QStringLiteral( "microphone" ) : QStringLiteral( "speaker" );
  int& asked = microphone ? m_config.captureBufferMsecs : m_config.playbackBufferMsecs;
  qCWarning( lcCallMedia ) << qPrintable( objectName() ) << "finds the" << qPrintable( device ) << "underfed:" << qRound( rate_percent ) << "% of real time with a"
                           << asked << "ms buffer, below the sound server's quantum -- started again with" << buffer_msecs << "ms";
  asked = buffer_msecs;
  bool started = false;
  if( microphone )
  {
    mp_capture->stop();
    mp_capture->setBufferMsecs( buffer_msecs );
    started = startCapture();
  }
  else
  {
    mp_playback->stop();
    mp_playback->setBufferMsecs( buffer_msecs );
    started = startPlayback();
  }
  updateStreamDelay();
  if( !started )
  {
    const QString why = microphone ? mp_capture->errorString() : mp_playback->errorString();
    qCWarning( lcCallMedia ) << qPrintable( objectName() ) << "cannot start the" << qPrintable( device ) << "again:" << qPrintable( why );
    emit failed( microphone ? Failure::Microphone : Failure::Other, QStringLiteral( "the %1 did not start again with a %2 ms buffer: %3" ).arg( device ).arg( buffer_msecs ).arg( why ) );
    return;
  }
  // The next call on this device starts with it: a device that needed it once is very likely held at the same quantum.
  const QByteArray device_id = microphone ? mp_capture->deviceId() : mp_playback->deviceId();
  if( !device_id.isEmpty() )
    emit deviceBufferLearned( microphone, device_id, buffer_msecs );
}

void CallMediaEngine::onDeviceStopped( bool microphone, const QString& reason )
{
  if( !m_running )
    return;
  const QString device = microphone ? QStringLiteral( "microphone" ) : QStringLiteral( "speaker" );
  // A device that keeps stopping is not restarted for ever: past the bound, the call ends as with none at all.
  QList<qint64>& restarts = m_deviceRestartsMsecs[ microphone ];
  const qint64 now = monotonicMsecs();
  restarts.removeIf( [ this, now ]( qint64 at ) { return now - at >= m_config.deviceRestartWindowMsecs; } );
  if( restarts.size() >= m_config.deviceRestartMax )
  {
    qCWarning( lcCallMedia ) << qPrintable( objectName() ) << "lost the" << qPrintable( device ) << "(" << qPrintable( reason ) << ") again:" << restarts.size()
                             << "restart(s) within" << m_config.deviceRestartWindowMsecs << "ms -- the call ends";
    emit failed( microphone ? Failure::Microphone : Failure::Other, QStringLiteral( "the %1 keeps stopping (%2): %3 restart(s) within %4 s" )
                   .arg( device, reason ).arg( restarts.size() ).arg( m_config.deviceRestartWindowMsecs / 1000 ) );
    return;
  }
  restarts.append( now );
  // Started again: the chooser names the person's device if it is still there, else the system's default -- never the one gone.
  const bool restarted = microphone ? startCapture() : startPlayback();
  if( !restarted )
  {
    const QString why = microphone ? mp_capture->errorString() : mp_playback->errorString();
    qCWarning( lcCallMedia ) << qPrintable( objectName() ) << "lost the" << qPrintable( device ) << "(" << qPrintable( reason ) << ") and none other starts:" << qPrintable( why );
    emit failed( microphone ? Failure::Microphone : Failure::Other, QStringLiteral( "the %1 was lost (%2) and no other starts: %3" ).arg( device, reason, why ) );
    return;
  }
  qCWarning( lcCallMedia ) << qPrintable( objectName() ) << "lost the" << qPrintable( device ) << "(" << qPrintable( reason ) << ") -- the call goes on with the system's default";
  emit deviceLost( device, reason );
}

void CallMediaEngine::setFarEnd( const QUuid& far_end )
{
  m_farEnd = far_end;
}

void CallMediaEngine::sendFrame( const QByteArray& frame )
{
  const auto way = static_cast<SmartCallTalkMode::Way>( m_talkWay );
  // Push-to-talk: nothing leaves unless the button is held.
  if( SmartCallTalkMode::isPushToTalk( way ) && !m_talking )
    return;
  if( way == SmartCallTalkMode::Way::PushToTalkData )
  {
    bool ok = false;
    const AudioMediaFrame media = AudioMediaFrame::fromByteArray( frame, &ok );
    if( !ok )
      return;
    if( m_pendingVoice.isEmpty() )
      m_pendingTimestamp = static_cast<quint32>( monotonicMsecs() );
    m_pendingPrefix = media.prefix();
    m_pendingVoice.append( media.packet() );
    if( m_pendingVoice.size() >= m_config.pttFramesPerMessage )
      flushVoice( false );
    return;
  }
  // Straight from this thread: the channel posts the plaintext to its own thread, which seals and writes.
  const double started = monotonicMsecsPrecise();
  if( !withChannel( [ &frame ]( LiveChannel& channel ) { channel.send( c_mediaStream, frame ); } ) )
    return;
  noteSample( m_outboundHopMsecs, monotonicMsecsPrecise() - started );
}

void CallMediaEngine::setFrameReceiver( FrameReceiver )
{
  // The far end's frames come through onLiveFrame(), into the ring.
}

void CallMediaEngine::onLiveFrame( const QUuid& from, quint8 stream_id, quint32 sequence, quint32 timestamp_msecs, const QByteArray& bytes,
                                   qint64 received_at_nsecs )
{
  if( from != m_farEnd || stream_id != c_mediaStream )
    return;
  m_inbox.push( CallInboundFrame{ from, sequence, timestamp_msecs, received_at_nsecs, bytes } );
  // Into the jitter buffer at once, on the media thread: one queued drain at a time, however many frames it finds.
  if( !m_drainPosted.exchange( true, std::memory_order_acq_rel ) )
    QMetaObject::invokeMethod( this, &CallMediaEngine::onDrainPosted, Qt::QueuedConnection );
}

void CallMediaEngine::onDrainPosted()
{
  // Cleared before draining: a frame pushed from here on posts another drain, never waits for the next tick.
  m_drainPosted.store( false, std::memory_order_release );
  drainInbox();
}

void CallMediaEngine::setChannel( LiveChannel* channel )
{
  const QMutexLocker locker( &m_channelMutex );
  mp_channel = channel;
}

void CallMediaEngine::abandonChannel()
{
  const QMutexLocker locker( &m_channelMutex );
  m_channelAbandoned = true;
}

bool CallMediaEngine::withChannel( const std::function<void( LiveChannel& )>& use )
{
  // **Deliberately the channel's own calls under the lock, nothing else**: setFrameReceiver() waits for a delivery in
  // progress, and a delivery never takes this lock (onLiveFrame() touches only the ring), so the two cannot wait on each other.
  const QMutexLocker locker( &m_channelMutex );
  if( m_channelAbandoned || mp_channel == nullptr )
    return false;
  use( *mp_channel );
  return true;
}

void CallMediaEngine::drainInbox()
{
  CallInboundFrame frame;
  while( m_inbox.pop( frame ) )
  {
    if( !mp_receiver )
      continue;
    const qint64 now_nsecs = LiveChannelFrameReceiver::nowNsecs();
    // Older than the deepest the jitter buffer ever plays: too late to be heard, and it would only start the buffer on a backlog.
    if( now_nsecs - frame.receivedAtNsecs > static_cast<qint64>( m_config.jitter.maxMsecs ) * 1000000 )
    {
      ++m_inboxStale;
      continue;
    }
    const qint64 arrival_msecs = frame.receivedAtNsecs / 1000000; // the same steady clock as the jitter buffer's, in its unit
    noteSample( m_inboundHopMsecs, static_cast<double>( now_nsecs - frame.receivedAtNsecs ) / 1.0e6 );
    // The sender's clock is the low 32 bits of the same monotonic clock: the difference read as signed survives the wrap.
    noteSample( m_oneWayMsecs, static_cast<double>( static_cast<qint32>( static_cast<quint32>( arrival_msecs ) - frame.timestampMsecs ) ) );
    mp_receiver->receiveFrame( frame.sequence, static_cast<qint64>( frame.timestampMsecs ), frame.bytes, arrival_msecs );
    // Push-to-talk over the live channel: frames come only while the far end talks, so their silence ends its burst.
    if( mp_liveVoiceIdleTimer != nullptr && static_cast<SmartCallTalkMode::Way>( m_talkWay ) == SmartCallTalkMode::Way::PushToTalkLive )
      mp_liveVoiceIdleTimer->start();
  }
}

void CallMediaEngine::noteSample( QList<double>& samples, double value )
{
  samples.append( value );
  if( samples.size() > c_maxHopSamples )
    samples.removeFirst();
}

void CallMediaEngine::setMuted( bool muted )
{
  m_muted = muted;
  if( mp_sender )
    mp_sender->setMuted( muted );
}

void CallMediaEngine::setOnHold( bool on_hold )
{
  m_onHold = on_hold;
  if( mp_sender )
    mp_sender->setOnHold( on_hold );
}

void CallMediaEngine::setEncoderTargets( int bitrate_bps, int loss_percent )
{
  // Over Bluetooth the push-to-talk encoder keeps its own numbers: the adaptation reads the live channel's Stats.
  if( static_cast<SmartCallTalkMode::Way>( m_talkWay ) == SmartCallTalkMode::Way::PushToTalkData )
    return;
  if( mp_sender )
    mp_sender->setEncoderTargets( bitrate_bps, loss_percent );
}

void CallMediaEngine::setPacketMsecs( int packet_msecs )
{
  m_packetMsecs = packet_msecs;
  // Over Bluetooth the push-to-talk encoder keeps its long frames: the adaptation reads the live channel's Stats.
  if( static_cast<SmartCallTalkMode::Way>( m_talkWay ) == SmartCallTalkMode::Way::PushToTalkData )
    return;
  if( mp_sender )
    mp_sender->setFrameMsecs( packet_msecs > 0 ? packet_msecs : m_config.encoder.frameMsecs );
}

OpusEncoderConfig CallMediaEngine::encoderConfigForWay() const
{
  if( static_cast<SmartCallTalkMode::Way>( m_talkWay ) != SmartCallTalkMode::Way::PushToTalkData )
  {
    OpusEncoderConfig encoder = m_config.encoder;
    if( m_packetMsecs > 0 )
      encoder.frameMsecs = m_packetMsecs;
    return encoder.clamped();
  }
  OpusEncoderConfig encoder = m_config.encoder;
  encoder.bitrateBps = m_config.pttBitrateBps;
  encoder.frameMsecs = m_config.pttFrameMsecs;
  return encoder.clamped();
}

JitterBufferConfig CallMediaEngine::jitterConfigForWay() const
{
  if( static_cast<SmartCallTalkMode::Way>( m_talkWay ) != SmartCallTalkMode::Way::PushToTalkData )
    return m_config.jitter;
  JitterBufferConfig jitter = m_config.jitter;
  jitter.frameMsecs = m_config.pttFrameMsecs;
  jitter.initialMsecs = m_config.pttJitterInitialMsecs;
  jitter.minMsecs = m_config.pttJitterMinMsecs;
  jitter.maxMsecs = m_config.pttJitterMaxMsecs;
  jitter.maxConcealFrames = m_config.pttMaxConcealFrames;
  return jitter.clamped();
}

void CallMediaEngine::setTalkWay( int way )
{
  if( way == m_talkWay )
    return;
  const bool was_data = static_cast<SmartCallTalkMode::Way>( m_talkWay ) == SmartCallTalkMode::Way::PushToTalkData;
  if( was_data && m_talking )
    flushVoice( true ); // a burst under way ends with the old way
  m_talkWay = way;
  m_talking = false;
  const bool is_data = static_cast<SmartCallTalkMode::Way>( m_talkWay ) == SmartCallTalkMode::Way::PushToTalkData;
  // The encoder and the jitter buffer follow the path: long frames and a deep buffer over Bluetooth, the call's own elsewhere.
  if( was_data != is_data && mp_sender && mp_receiver )
  {
    mp_sender = std::make_unique<AudioSendPipeline>( encoderConfigForWay(), mp_processor.get(), this );
    mp_sender->setMuted( m_muted );
    mp_sender->setOnHold( m_onHold );
    mp_receiver = std::make_unique<AudioReceivePipeline>( jitterConfigForWay(), m_config.decoderComplexity, mp_processor.get() );
    m_heardBurst = -1;
  }
  qCDebug( lcCallMedia ) << qPrintable( objectName() ) << "talks" << way << ( is_data ? "over the plugin's data" : "over the live channel" );
}

void CallMediaEngine::setTalking( bool talking, quint16 burst_id )
{
  if( talking == m_talking || !SmartCallTalkMode::isPushToTalk( static_cast<SmartCallTalkMode::Way>( m_talkWay ) ) )
    return;
  if( talking )
  {
    m_burstId = burst_id;
    m_burstSequence = 0;
    m_pendingVoice.clear();
    m_talking = true;
    return;
  }
  if( static_cast<SmartCallTalkMode::Way>( m_talkWay ) == SmartCallTalkMode::Way::PushToTalkData )
    flushVoice( true );
  m_talking = false;
}

void CallMediaEngine::dropBurst()
{
  m_pendingVoice.clear();
  m_talking = false;
}

void CallMediaEngine::flushVoice( bool last )
{
  CallVoicePayload payload;
  payload.burstId = m_burstId;
  payload.sequence = m_burstSequence;
  payload.timestampMsecs = m_pendingVoice.isEmpty() ? static_cast<quint32>( monotonicMsecs() ) : m_pendingTimestamp;
  payload.frameMsecs = static_cast<quint8>( encoderConfigForWay().frameMsecs );
  payload.last = last;
  payload.mediaPrefix = m_pendingPrefix;
  payload.frames = m_pendingVoice;
  m_burstSequence = static_cast<quint16>( m_burstSequence + m_pendingVoice.size() );
  m_pendingVoice.clear();
  if( payload.frames.isEmpty() && !last )
    return;
  emit voiceMessageReady( payload.toByteArray() );
}

void CallMediaEngine::acceptVoiceMessage( const QByteArray& bytes )
{
  bool ok = false;
  const CallVoicePayload payload = CallVoicePayload::fromByteArray( bytes, &ok );
  if( !ok )
  {
    ++m_voiceMessagesRefused;
    return;
  }
  if( !mp_receiver || payload.frames.isEmpty() )
    return;
  // A new burst starts the jitter buffer afresh: filled to its target before a sample plays, as a walkie-talkie's.
  if( payload.burstId != m_heardBurst )
  {
    JitterBufferConfig jitter = jitterConfigForWay();
    jitter.frameMsecs = payload.frameMsecs;
    mp_receiver = std::make_unique<AudioReceivePipeline>( jitter.clamped(), m_config.decoderComplexity, mp_processor.get() );
    m_heardBurst = payload.burstId;
  }
  const qint64 arrival_msecs = LiveChannelFrameReceiver::nowNsecs() / 1000000;
  for( qsizetype index = 0; index < payload.frames.size(); ++index )
  {
    if( payload.frames.at( index ).isEmpty() )
      continue; // a gap: its sequence stays missing, and the jitter buffer conceals it
    mp_receiver->receiveFrame( payload.sequenceOf( index ), static_cast<qint64>( payload.senderMsecsOf( index ) ),
                               AudioMediaFrame::fromPrefix( payload.mediaPrefix, payload.frames.at( index ) ).toByteArray(), arrival_msecs );
  }
}

void CallMediaEngine::setFarEndFrameMsecs( int frame_msecs )
{
  if( frame_msecs == m_config.jitter.frameMsecs || frame_msecs <= 0 )
    return;
  // Each side sends at its own frame duration; the receiver counts in the sender's.
  m_config.jitter.frameMsecs = frame_msecs;
  m_config.jitter = m_config.jitter.clamped();
  // Over Bluetooth each burst says its own frame duration: the push-to-talk buffer stays.
  if( mp_receiver && static_cast<SmartCallTalkMode::Way>( m_talkWay ) != SmartCallTalkMode::Way::PushToTalkData )
    mp_receiver = std::make_unique<AudioReceivePipeline>( m_config.jitter, m_config.decoderComplexity, mp_processor.get() );
  qCDebug( lcCallMedia ) << qPrintable( objectName() ) << "counts the far end's frames in" << m_config.jitter.frameMsecs << "ms";
}

void CallMediaEngine::restartJitterStatistics()
{
  if( !mp_receiver )
    return;
  drainInbox(); // what came the old way is learnt as the old way's
  mp_receiver->restartJitterStatistics();
  qCDebug( lcCallMedia ) << qPrintable( objectName() ) << "starts the jitter statistics again: the far end's frames come another way";
}

void CallMediaEngine::updateStreamDelay()
{
  if( !mp_processor )
    return;
  // What a played sample waits in the playout's ring, then inside the speaker's batch; its echo inside the microphone's.
  // Each device by what it really moves at once, not by the buffer asked: a buffer grown past the quantum is never full.
  // Inside a batch a sample waits half of it on average: the pull or the delivery is at one end, the sample anywhere.
  double ring_msecs = m_config.playout.tickMsecs;
  double speaker_msecs = m_config.playbackBufferMsecs;
  if( mp_playout && !mp_playout->ringFillMsecs().isEmpty() )
    ring_msecs = audioPercentile( mp_playout->ringFillMsecs(), 50 );
  if( mp_playout && !mp_playout->devicePullFrames().isEmpty() )
    speaker_msecs = AudioPipelineFormat::msecsOf( qRound64( audioPercentile( mp_playout->devicePullFrames(), 50 ) ) );
  const double microphone_msecs = m_captureBatchFrames.isEmpty()
                                    ? static_cast<double>( m_config.captureBufferMsecs )
                                    : AudioPipelineFormat::msecsOf( qRound64( audioPercentile( m_captureBatchFrames, 50 ) ) );
  mp_processor->setStreamDelayMsecs( qRound( ring_msecs + ( speaker_msecs + microphone_msecs ) / 2.0 ) );
}

void CallMediaEngine::reportStats()
{
  updateStreamDelay();
  emit statsReady( stats() );
}

QVariantMap CallMediaEngine::stats() const
{
  QVariantMap map;
  if( !mp_sender || !mp_receiver )
    return map;
  const JitterBufferCounters counters = mp_receiver->jitterBuffer().counters();
  map.insert( QStringLiteral( "framesSent" ), mp_sender->framesSent() );
  map.insert( QStringLiteral( "packetBytesSent" ), mp_sender->packetBytesSent() );
  map.insert( QStringLiteral( "bitrateBps" ), mp_sender->encoder().config().bitrateBps );
  map.insert( QStringLiteral( "lossPercentAsked" ), mp_sender->encoder().config().expectedLossPercent );
  map.insert( QStringLiteral( "packetMsecs" ), mp_sender->frameMsecs() );
  map.insert( QStringLiteral( "framesReceived" ), counters.received );
  map.insert( QStringLiteral( "framesPlayed" ), counters.played );
  map.insert( QStringLiteral( "framesLate" ), counters.late );
  map.insert( QStringLiteral( "framesDuplicate" ), counters.duplicate );
  map.insert( QStringLiteral( "framesReordered" ), counters.reordered );
  map.insert( QStringLiteral( "framesRecovered" ), counters.recovered );
  map.insert( QStringLiteral( "framesConcealed" ), counters.concealed );
  map.insert( QStringLiteral( "framesStretched" ), counters.stretched );
  map.insert( QStringLiteral( "framesDroppedForDelay" ), counters.droppedForDelay );
  map.insert( QStringLiteral( "framesMalformed" ), mp_receiver->malformedFrames() );
  map.insert( QStringLiteral( "unknownCodecFrames" ), mp_receiver->unknownCodecFrames() );
  map.insert( QStringLiteral( "jitterTargetMsecs" ), counters.targetMsecs );
  map.insert( QStringLiteral( "jitterDepthMsecs" ), counters.depthMsecs );
  map.insert( QStringLiteral( "jitterRestarts" ), counters.restarts );
  map.insert( QStringLiteral( "jitterPathChanges" ), counters.pathChanges );
  map.insert( QStringLiteral( "captureLevel" ), mp_sender->captureLevel().level() );
  map.insert( QStringLiteral( "playbackLevel" ), mp_receiver->playbackLevel().level() );
  map.insert( QStringLiteral( "farEndMuted" ), mp_receiver->isFarEndMuted() );
  map.insert( QStringLiteral( "farEndOnHold" ), mp_receiver->isFarEndOnHold() );
  map.insert( QStringLiteral( "outboundHopP50Msecs" ), audioPercentile( m_outboundHopMsecs, 50 ) );
  map.insert( QStringLiteral( "outboundHopP99Msecs" ), audioPercentile( m_outboundHopMsecs, 99 ) );
  map.insert( QStringLiteral( "inboxDropped" ), static_cast<qulonglong>( m_inbox.dropped() ) );
  map.insert( QStringLiteral( "inboxStale" ), m_inboxStale );
  map.insert( QStringLiteral( "talkWay" ), m_talkWay );
  map.insert( QStringLiteral( "voiceMessagesRefused" ), m_voiceMessagesRefused );
  map.insert( QStringLiteral( "inboundHopP50Msecs" ), audioPercentile( m_inboundHopMsecs, 50 ) );
  map.insert( QStringLiteral( "inboundHopP99Msecs" ), audioPercentile( m_inboundHopMsecs, 99 ) );
  map.insert( QStringLiteral( "oneWayP50Msecs" ), audioPercentile( m_oneWayMsecs, 50 ) );
  map.insert( QStringLiteral( "oneWayP99Msecs" ), audioPercentile( m_oneWayMsecs, 99 ) );
  if( mp_playout )
  {
    map.insert( QStringLiteral( "devicePullP50Msecs" ), audioPercentile( mp_playout->devicePullMsecs(), 50 ) );
    map.insert( QStringLiteral( "devicePullP99Msecs" ), audioPercentile( mp_playout->devicePullMsecs(), 99 ) );
    map.insert( QStringLiteral( "devicePullP50Frames" ), audioPercentile( mp_playout->devicePullFrames(), 50 ) );
    map.insert( QStringLiteral( "devicePullMaxFrames" ), audioPercentile( mp_playout->devicePullFrames(), 100 ) );
    map.insert( QStringLiteral( "microphoneBatchP50Frames" ), audioPercentile( m_captureBatchFrames, 50 ) );
    map.insert( QStringLiteral( "microphoneBatchMaxFrames" ), audioPercentile( m_captureBatchFrames, 100 ) );
    map.insert( QStringLiteral( "deviceUnderruns" ), mp_playout->deviceUnderruns() );
    map.insert( QStringLiteral( "ringFillP50Msecs" ), audioPercentile( mp_playout->ringFillMsecs(), 50 ) );
    map.insert( QStringLiteral( "ringFillP99Msecs" ), audioPercentile( mp_playout->ringFillMsecs(), 99 ) );
    map.insert( QStringLiteral( "playoutTicksAdded" ), mp_playout->ticksAdded() );
    map.insert( QStringLiteral( "playoutTicksSkipped" ), mp_playout->ticksSkipped() );
    map.insert( QStringLiteral( "playoutResyncs" ), mp_playout->tickResyncs() );
    map.insert( QStringLiteral( "playoutLowestMarginMsecs" ), mp_playout->lowestMarginMsecs() );
    map.insert( QStringLiteral( "speakerBufferMsecs" ), m_config.playbackBufferMsecs );
    map.insert( QStringLiteral( "microphoneBufferMsecs" ), m_config.captureBufferMsecs );
    map.insert( QStringLiteral( "speakerBufferGrowths" ), m_speakerBuffer.growths() );
    map.insert( QStringLiteral( "microphoneBufferGrowths" ), m_microphoneBuffer.growths() );
    map.insert( QStringLiteral( "speakerRatePercent" ), m_speakerBuffer.lastRatePercent() );
    map.insert( QStringLiteral( "microphoneRatePercent" ), m_microphoneBuffer.lastRatePercent() );
  }
  if( m_measureLag )
  {
    map.insert( QStringLiteral( "mediaLagP50Msecs" ), audioPercentile( m_mediaLagMsecs, 50 ) );
    map.insert( QStringLiteral( "mediaLagP99Msecs" ), audioPercentile( m_mediaLagMsecs, 99 ) );
    map.insert( QStringLiteral( "mediaLagMaxMsecs" ), audioPercentile( m_mediaLagMsecs, 100 ) );
    map.insert( QStringLiteral( "playoutBusyP99Msecs" ), audioPercentile( m_playoutBusyMsecs, 99 ) );
    map.insert( QStringLiteral( "playoutBusyMaxMsecs" ), audioPercentile( m_playoutBusyMsecs, 100 ) );
    map.insert( QStringLiteral( "captureBusyP99Msecs" ), audioPercentile( m_captureBusyMsecs, 99 ) );
    map.insert( QStringLiteral( "captureBusyMaxMsecs" ), audioPercentile( m_captureBusyMsecs, 100 ) );
    map.insert( QStringLiteral( "speakerPullsOnMediaThread" ), m_speakerPullsHere.load() );
  }
  map.insert( QStringLiteral( "processor" ), mp_processor ? mp_processor->name() : QString() );
  if( mp_processor )
    map.insert( mp_processor->statistics() );
  if( mp_syntheticSource )
  {
    map.insert( QStringLiteral( "marksSent" ), mp_syntheticSource->marksSent() );
    map.insert( QStringLiteral( "markEmissions" ), toVariantList( mp_syntheticSource->markEmissionMsecs() ) );
  }
  if( mp_syntheticSink )
  {
    map.insert( QStringLiteral( "marksHeard" ), mp_syntheticSink->marksHeard() );
    map.insert( QStringLiteral( "markHearings" ), toVariantList( mp_syntheticSink->markHearingMsecs() ) );
  }
  return map;
}
