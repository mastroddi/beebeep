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


#include "ScreenShareSession.h"
#include "PluginHostInterface.h"
#include "BoundedThreadStop.h"
#include "ScreenShareCodec.h"
#include "ScreenShareEncodeWorker.h"
#include "ScreenShareFraming.h"
#include "ScreenShareFrameParts.h"
#include "ScreenShareImageCodec.h"
#include "ScreenShareCaptureHandle.h"
#include "ScreenShareGuiMessage.h"
#include "ScreenShareQtCaptureSource.h"
#include "ScreenShareSyntheticSource.h"

#include <QCryptographicHash>
#include <QLoggingCategory>
#include <QRandomGenerator>

#include <algorithm>

const QString ScreenShareSession::c_optimizeForVideoOption = QStringLiteral( "optimizeForVideo" );
const QString ScreenShareSession::c_pauseOption = QStringLiteral( "pause" );

ScreenShareSession::ScreenShareSession( PluginHostInterface* host, const ScreenShareConfig& config, QObject* parent )
  : QObject( parent )
  , mp_host( host )
  , m_config( config )
{
  setObjectName( QStringLiteral( "ScreenShareSession" ) );
  m_monotonic.start();
  m_tickTimer.setInterval( c_tickMsecs );
  connect( &m_tickTimer, &QTimer::timeout, this, &ScreenShareSession::tick );
  m_captureTimer.setInterval( 1000 / std::max( 1, m_config.maxFramesPerSecond ) );
  m_captureTimer.setTimerType( Qt::PreciseTimer ); // the pace of the captures: a coarse timer's 5 % is a frame lost now and then
  connect( &m_captureTimer, &QTimer::timeout, this, &ScreenShareSession::captureTick );
  m_sourceFactory = &ScreenShareSession::defaultSource;
}

ScreenShareSession::~ScreenShareSession()
{
  stopEncoder();
  if( mp_view && mp_view->stopDecoding( mp_host->logCategory() ) == BoundedThreadStop::Outcome::LeftRunning )
    mp_host->noteThreadLeftRunning();
}

std::unique_ptr<ScreenShareSourceInterface> ScreenShareSession::defaultSource( const ScreenShareConfig& config, const Clock& clock )
{
#ifndef QT_NO_DEBUG
  if( config.captureBackend == QLatin1String( "synthetic" ) )
    return std::make_unique<ScreenShareSyntheticSource>( QSize( config.syntheticWidth, config.syntheticHeight ), config.syntheticPattern, clock );
#else
  Q_UNUSED( config ) Q_UNUSED( clock ) // a release build takes no synthetic screen: a share is always the real one there
#endif
  return nullptr; // the real screen is the GUI part's to capture (capturesThroughGuiPart())
}

bool ScreenShareSession::capturesThroughGuiPart() const
{
#if defined( BEEBEEP_SCREENSHARE_QT_CAPTURE )
  return mp_host->makesGuiParts();
#else
  return false; // a viewer-only build captures nothing
#endif
}

QString ScreenShareSession::noCaptureReason()
{
#if defined( BEEBEEP_SCREENSHARE_QT_CAPTURE )
  return QStringLiteral( "no screen in an instance without a window system" );
#else
  return QStringLiteral( "no screen capture in this build" );
#endif
}

void ScreenShareSession::setEncodingThreaded( bool threaded )
{
  m_encodingThreaded = threaded;
}

void ScreenShareSession::setSourceFactory( SourceFactory factory )
{
  m_sourceFactory = std::move( factory );
}

ScreenShareSession::Clock ScreenShareSession::encoderClock() const
{
  // The worker's clock: the session's own inline (a test's), one of the worker's own on its thread.
  Clock clock = m_encodingThreaded ? Clock() : m_clock;
  if( !clock )
  {
    auto started = std::make_shared<QElapsedTimer>();
    started->start();
    clock = [ started ]() { return started->elapsed(); };
  }
  return clock;
}

bool ScreenShareSession::startCapture( std::unique_ptr<ScreenShareSourceInterface> source, QString error )
{
  if( source && !source->start( &error ) )
  {
    m_captureRefused = source->refused();
    source.reset();
  }
  if( !source )
  {
    m_captureFailure = error;
    qCWarning( mp_host->logCategory() ) << qPrintable( objectName() ) << "cannot share the screen --" << error;
    return false;
  }
  // The Offer's size from the first frame, its title from the source: a real capture has no frame yet (its first one
  // comes a moment later and sizes the viewer at its keyframe), but its screen's name is known now.
  const QImage first = ScreenShareEncodeWorker::scaledToEdge( source->newestFrame(), m_config.maxEdgePixels );
  if( !first.isNull() )
    setStream( first.width(), first.height(), source->title() );
  else
    setStream( m_width, m_height, source->title() );

  mp_encoder = new ScreenShareEncodeWorker( m_config, QRandomGenerator::global()->generate64(), std::move( source ), m_encoderClock );
  if( m_encodingThreaded )
  {
    mp_encodeThread = std::make_unique<QThread>();
    mp_encodeThread->setObjectName( QStringLiteral( "ScreenShareEncode" ) );
    mp_encoder->moveToThread( mp_encodeThread.get() );
    connect( mp_encodeThread.get(), &QThread::finished, mp_encoder, &QObject::deleteLater );
    mp_encodeThread->start();
  }
  else
  {
    mp_encoder->setParent( this );
  }
  mp_encoder->setOptimizeForVideo( m_optimizeForVideo ); // not running yet: called here, on any thread
  connect( mp_encoder, &ScreenShareEncodeWorker::frameEncoded, this, &ScreenShareSession::onFrameEncoded );
  connect( mp_encoder, &ScreenShareEncodeWorker::captureFailed, this, &ScreenShareSession::onCaptureFailed );
  m_captureTimer.start();
  return true;
}

void ScreenShareSession::stopEncoder()
{
  m_captureTimer.stop();
  if( mp_encoder == nullptr )
    return;
  if( m_encodingThreaded )
  {
    // The worker (and the source with it) goes with the thread's end: nothing is encoded after this. **Within a deadline**:
    // a capture stuck in the system must not stop this thread -- Core's -- for good. The worker owns its source and talks
    // to this object by signals only: nothing of it is left to cut.
    if( BoundedThreadStop::stopWithin( mp_encodeThread, c_encodeStopMsecs, mp_host->logCategory(), "ScreenShareSession" ) == BoundedThreadStop::Outcome::LeftRunning )
      mp_host->noteThreadLeftRunning();
  }
  else
  {
    delete mp_encoder;
  }
  mp_encoder = nullptr;
  m_encoding.clear();
}

void ScreenShareSession::captureTick()
{
  ++m_captureTick;
  pumpFrames();
}

void ScreenShareSession::pumpFrames()
{
  if( !m_isSharer || mp_encoder == nullptr || m_ending || m_state == State::Ended || m_paused )
    return;
  // The requests decided first: an inline encoder answers inside the call, and the answer sends.
  QList<std::pair<QUuid, bool>> requests;
  for( const ScreenShareViewer& viewer : std::as_const( m_viewers ) )
  {
    if( viewer.state != ScreenShareViewer::State::Watching || m_encoding.contains( viewer.userId ) || !canSendTo( viewer.userId ) )
      continue;
    m_encoding.insert( viewer.userId );
    requests.append( { viewer.userId, viewer.keyframeDue } );
  }
  const quint64 capture_tick = m_captureTick;
  for( const auto& [ viewer_id, keyframe ] : std::as_const( requests ) )
  {
    ScreenShareEncodeWorker* encoder = mp_encoder;
    if( encoder == nullptr )
      break;
    QMetaObject::invokeMethod( encoder, [ encoder, viewer_id, keyframe, capture_tick ]() { encoder->encode( viewer_id, keyframe, capture_tick ); } );
  }
}

void ScreenShareSession::onFrameEncoded( const ScreenShareEncodedFrame& frame, const QVariantMap& stats, const QString& screen_hash, int encode_msecs )
{
  m_encoding.remove( frame.viewer );
  m_encoderStats = stats;
  m_screenHash = screen_hash;
  // A frame encoded as the pause came says what the encoder saw before it: the detection starts again from empty.
  const bool video_found = !m_paused && stats.value( QStringLiteral( "videoFound" ) ).toBool();
  if( video_found != m_videoFound )
  {
    m_videoFound = video_found;
    qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << ( video_found ? "finds a film:" : "no film any more:" ) << framesPerSecond()
                                      << "frames a second";
    m_captureTimer.setInterval( 1000 / framesPerSecond() );
  }
  ++m_encodes;
  m_encodeMsecsTotal += static_cast<quint64>( std::max( 0, encode_msecs ) );
  if( m_ending || m_state == State::Ended )
    return;
  const auto it = m_viewers.constFind( frame.viewer );
  if( it == m_viewers.constEnd() || it->state != ScreenShareViewer::State::Watching )
    return;
  if( frame.size.isValid() && ( frame.size.width() != m_width || frame.size.height() != m_height ) )
    setStream( frame.size.width(), frame.size.height(), m_title ); // the encoder made every viewer's next frame a keyframe already
  if( !frame.isEmpty() )
    sendFrame( frame.viewer, frame.operations, frame.keyframe, frame.cursor );
  else if( frame.size.isValid() && frame.cursor != it->lastCursor && canSendTo( frame.viewer ) )
    sendFrame( frame.viewer, {}, false, frame.cursor ); // only the pointer moved: a keep-alive carries it
  emit changed();
}

void ScreenShareSession::onCaptureFailed( const QString& reason, bool refused )
{
  if( m_ending )
    return;
  m_captureFailure = reason;
  m_captureRefused = refused;
  qCWarning( mp_host->logCategory() ) << qPrintable( objectName() ) << ( refused ? "the system refuses the screen capture --" : "the screen capture stopped --" ) << reason;
  const ScreenShareControlPayload::StopReason stop_reason = refused ? ScreenShareControlPayload::StopReason::CaptureRefused
                                                                    : ScreenShareControlPayload::StopReason::CaptureFailed;
  for( ScreenShareViewer& viewer : m_viewers )
  {
    if( viewer.state != ScreenShareViewer::State::Left )
      letViewerGo( viewer, stop_reason, true );
  }
  endLater( PluginSessionControlPayload::Reason::Error );
}

void ScreenShareSession::setClock( Clock clock )
{
  m_clock = std::move( clock );
}

qint64 ScreenShareSession::now() const
{
  return m_clock ? m_clock() : m_monotonic.elapsed();
}

void ScreenShareSession::setStream( int width, int height, const QString& title )
{
  m_width = std::clamp( width, 0, 0xFFFF );
  m_height = std::clamp( height, 0, 0xFFFF );
  m_title = title;
  emit changed();
}

void ScreenShareSession::onStarted( const QList<PluginParticipant>& participants )
{
  const QUuid local = mp_host->localUserId();
  m_sharerId = mp_host->inviterId();
  m_isSharer = !m_sharerId.isNull() && m_sharerId == local;
  for( const PluginParticipant& participant : participants )
  {
    if( participant.userId == m_sharerId )
      m_sharerName = participant.displayName;
  }
  m_participants = participants;
  m_startedAtMsecs = now();
  m_lastHeardAtMsecs = m_startedAtMsecs;
  m_started = true;

  if( m_isSharer )
  {
    m_encoderClock = encoderClock();
    std::unique_ptr<ScreenShareSourceInterface> source = m_sourceFactory ? m_sourceFactory( m_config, m_encoderClock ) : nullptr;
    if( !source && capturesThroughGuiPart() )
    {
      // The real screen, captured by the GUI part on the GUI thread: asked once the part said ready, the Offer when
      // its frames come (onGuiPartMessage()); tick() bounds the wait for the part, not the person choosing a screen.
      m_awaitingCapture = true;
      qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << "waits for the interface's screen capture";
      if( m_guiPartReady )
        requestCapture();
      m_tickTimer.start();
      emit changed();
      return;
    }
    beginSharing( std::move( source ), source ? QString() : noCaptureReason() );
    return;
  }
  mp_view = std::make_unique<ScreenShareViewController>( m_config.viewerCacheBytes, m_decodingThreaded );
  connect( mp_view.get(), &ScreenShareViewController::frameDecoded, this, &ScreenShareSession::onFrameDecoded );
  connect( mp_view.get(), &ScreenShareViewController::pictureChanged, this, [ this ]() {
    m_picturePending = true;
    offerPicture();
  } );
  qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << "watching the screen of" << m_sharerName;
  m_tickTimer.start();
  emit changed();
}

void ScreenShareSession::requestCapture()
{
  m_captureRequested = true;
  // **Deliberately at the higher rate from the start**: Qt applies a new maximum only when the capture starts
  // again, which on Wayland asks the user to choose a screen once more; the worker takes fewer captures itself.
  mp_host->sendToGuiPart( ScreenShareGuiMessage::startCapture( std::max( m_config.maxFramesPerSecond, m_config.videoFramesPerSecond ) ) );
}

void ScreenShareSession::onGuiPartMessage( const QVariant& value )
{
  switch( ScreenShareGuiMessage::kindOf( value ) )
  {
  case ScreenShareGuiMessage::Kind::Ready:
    m_guiPartReady = true;
    if( m_awaitingCapture && !m_captureRequested )
      requestCapture();
    if( mp_view && !mp_view->picture().isNull() )
    {
      // A part made late, or a window opened again: the newest picture alone, whatever was decoded before.
      m_picturePending = true;
      offerPicture();
    }
    break;
  case ScreenShareGuiMessage::Kind::Shown:
    m_pictureInFlight = false;
    offerPicture();
    break;
  case ScreenShareGuiMessage::Kind::Capture:
  {
    if( !m_awaitingCapture )
      return; // too late: the wait ended, or the share did
    m_awaitingCapture = false;
    const ScreenShareCaptureHandle handle = value.value<ScreenShareCaptureHandle>();
    if( handle.frames )
      beginSharing( std::make_unique<ScreenShareQtCaptureSource>( handle.frames ), QString() );
    else
    {
      m_captureRefused = handle.refused;
      beginSharing( nullptr, handle.error.isEmpty() ? QStringLiteral( "the screen capture failed" ) : handle.error );
    }
    break;
  }
  default:
    qCWarning( mp_host->logCategory() ) << qPrintable( objectName() ) << "ignores a GUI part's message it does not know:" << value;
    break;
  }
}

void ScreenShareSession::beginSharing( std::unique_ptr<ScreenShareSourceInterface> source, const QString& error )
{
  const QUuid local = mp_host->localUserId();
  const QList<PluginParticipant>& participants = m_participants;
  if( !startCapture( std::move( source ), error ) )
  {
    m_hasStopReason = true;
    m_stopReason = m_captureRefused ? ScreenShareControlPayload::StopReason::CaptureRefused : ScreenShareControlPayload::StopReason::CaptureFailed;
    // No Offer went out: each invitee hears why the share it accepted ends at once, not a bare end. **On the next
    // turn**: from onStarted(), the host sends its Start to the invitees after that call returns, and a datum sent
    // from inside it would reach an invitee's host before the session runs there, which does not keep it. The end
    // follows it.
    QList<QUuid> invitees;
    for( const PluginParticipant& participant : participants )
    {
      if( participant.userId != local )
        invitees.append( participant.userId );
    }
    QTimer::singleShot( 0, this, [ this, invitees ]() {
      for( const QUuid& invitee : invitees )
        sendStop( invitee, m_stopReason, true );
    } );
    m_tickTimer.start();
    endLater( PluginSessionControlPayload::Reason::Error );
    emit changed();
    return;
  }
  for( const PluginParticipant& participant : participants )
  {
    if( participant.userId == local )
      continue;
    ScreenShareViewer viewer;
    viewer.userId = participant.userId;
    viewer.invitedAtMsecs = m_startedAtMsecs;
    viewer.direct = mp_host->pathTo( participant.userId ).kind == PluginParticipantPath::Kind::Direct;
    // **Bounded, not Fresh**: the viewer's session may start a moment after this one (its Start is on the way), and
    // the host holds a datum for a session not running yet without delivering it -- a Fresh Offer was lost so. The
    // host sends it again until it is taken, for as long as the Offer is worth anything.
    viewer.offerSequence = mp_host->sendTo( viewer.userId,
                                            packScreenShareMessage( ScreenShareMessage::Control,
                                                                    ScreenShareControlPayload::offer( static_cast<quint16>( m_width ), static_cast<quint16>( m_height ), m_title ).toByteArray() ),
                                            DeliveryClass::Bounded, static_cast<quint32>( m_config.offerTimeoutSecs ) * 1000u, SendPriority::Chat );
    m_viewers.insert( viewer.userId, viewer );
  }
  qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << "sharing with" << m_viewers.size() << "viewer(s)";
  m_tickTimer.start();
  emit changed();
}

void ScreenShareSession::onDataReceived( const QUuid& from, quint32 sequence, const QByteArray& bytes )
{
  if( m_state == State::Ended || m_ending )
    return;
  bool ok = false;
  ScreenShareMessage kind = ScreenShareMessage::Control;
  const QByteArray payload_bytes = unpackScreenShareMessage( bytes, &kind, &ok );
  if( !ok )
  {
    ++m_messagesDropped; // a newer build's kind, or nothing at all
    return;
  }
  switch( kind )
  {
  case ScreenShareMessage::Control:
  {
    const ScreenShareControlPayload control = ScreenShareControlPayload::fromByteArray( payload_bytes, &ok );
    if( ok )
      onControlReceived( from, sequence, control );
    else
      ++m_messagesDropped;
    break;
  }
  case ScreenShareMessage::Frame:
    onFrameReceived( from, payload_bytes );
    break;
  case ScreenShareMessage::NumMessages:
    ++m_messagesDropped;
    break;
  }
}

void ScreenShareSession::onControlReceived( const QUuid& from, quint32 sequence, const ScreenShareControlPayload& control )
{
  if( m_isSharer )
  {
    auto it = m_viewers.find( from );
    if( it == m_viewers.end() || it->state == ScreenShareViewer::State::Left )
    {
      ++m_messagesDropped;
      return;
    }
    ScreenShareViewer& viewer = it.value();
    switch( control.kind() )
    {
    case ScreenShareControlPayload::Kind::Ready:
      if( viewer.state == ScreenShareViewer::State::Invited )
      {
        viewer.state = ScreenShareViewer::State::Watching;
        viewer.codecs = control.codecs();
        viewer.cacheBytes = control.cacheBytes();
        viewer.keyframeDue = true;
        viewer.lastProgressAtMsecs = now();
        viewer.lastSentAtMsecs = viewer.lastProgressAtMsecs;
        setState( State::Running );
        if( mp_encoder != nullptr )
        {
          ScreenShareEncodeWorker* encoder = mp_encoder;
          const QUuid viewer_id = viewer.userId;
          const quint32 codecs = viewer.codecs;
          const quint32 cache_bytes = viewer.cacheBytes;
          QMetaObject::invokeMethod( encoder, [ encoder, viewer_id, codecs, cache_bytes ]() { encoder->addViewer( viewer_id, codecs, cache_bytes ); } );
        }
        if( m_paused )
          sendPause( viewer.userId ); // it learns why nothing comes; its keyframe waits for the resume
        pumpFrames(); // its keyframe at once
      }
      break;
    case ScreenShareControlPayload::Kind::FrameAck:
      if( viewer.state == ScreenShareViewer::State::Watching )
      {
        ++m_acksReceived;
        viewer.inFlight.removeIf( [ &control ]( const std::pair<quint32, quint64>& sent ) { return sent.first <= control.frameSeq(); } );
        viewer.lastAckedFrameSeq = std::max( viewer.lastAckedFrameSeq, control.frameSeq() );
        viewer.bytesAcked = std::min( std::max( viewer.bytesAcked, control.byteOffset() ), viewer.bytesSent );
        viewer.lastProgressAtMsecs = now();
        viewer.ackTimeoutKeyframeSent = false;
        pumpFrames(); // the window has room again: the newest change goes at once
      }
      break;
    case ScreenShareControlPayload::Kind::KeyframeRequest:
      ++m_keyframeRequestsReceived;
      viewer.keyframeDue = true;
      pumpFrames();
      break;
    case ScreenShareControlPayload::Kind::Stop:
      letViewerGo( viewer, control.reason(), false );
      endIfNobodyLeft();
      break;
    case ScreenShareControlPayload::Kind::Offer:
    case ScreenShareControlPayload::Kind::Pause:
    case ScreenShareControlPayload::Kind::NumKinds:
      ++m_messagesDropped; // a viewer never offers nor pauses
      break;
    }
    emit changed();
    return;
  }

  if( from != m_sharerId )
  {
    ++m_messagesDropped; // only the sharer speaks to a viewer
    return;
  }
  m_lastHeardAtMsecs = now();
  switch( control.kind() )
  {
  case ScreenShareControlPayload::Kind::Offer:
    // A capture with no frame yet offers 0 x 0, its size coming with the keyframe: only a size past the ceiling stops.
    if( control.width() > 0 && control.height() > 0 && !ScreenShareFramePayload::isPlausibleSize( control.width(), control.height() ) )
    {
      stopAsTooLarge( control.width(), control.height() );
      return;
    }
    m_width = control.width();
    m_height = control.height();
    m_title = control.title();
    if( m_state == State::Starting )
    {
      sendControl( m_sharerId, ScreenShareControlPayload::ready( ScreenShareImageCodec::decodableCodecs(), static_cast<quint32>( m_config.viewerCacheBytes ) ), SendPriority::Chat );
      m_awaitingKeyframe = true;
      setState( State::Running );
    }
    break;
  case ScreenShareControlPayload::Kind::Stop:
    m_hasStopReason = true;
    m_stopReason = control.reason();
    qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << "the sharer stopped --" << stopReasonWord( m_stopReason );
    // The viewer's window closes with the session: why, said through BeeBEEP's own notice, when the sharer's side
    // could not capture -- the viewer cannot fix it, but knows whom to tell.
    if( m_stopReason == ScreenShareControlPayload::StopReason::CaptureRefused )
      mp_host->notify( tr( "Screen sharing" ), tr( "%1's computer does not allow BeeBEEP to record the screen: nothing was shared" ).arg( m_sharerName ) );
    else if( m_stopReason == ScreenShareControlPayload::StopReason::CaptureFailed )
      mp_host->notify( tr( "Screen sharing" ), tr( "%1's screen could not be captured: the sharing ended" ).arg( m_sharerName ) );
    break;
  case ScreenShareControlPayload::Kind::Pause:
    // Bounded, so a retry may land after a later change: only the newest send counts.
    if( sequence > m_pauseSequence )
    {
      m_pauseSequence = sequence;
      m_paused = control.paused();
      qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << ( m_paused ? "the sharer paused" : "the sharer resumed" );
    }
    break;
  case ScreenShareControlPayload::Kind::Ready:
  case ScreenShareControlPayload::Kind::FrameAck:
  case ScreenShareControlPayload::Kind::KeyframeRequest:
  case ScreenShareControlPayload::Kind::NumKinds:
    ++m_messagesDropped; // a sharer never asks these
    break;
  }
  emit changed();
}

void ScreenShareSession::onFrameReceived( const QUuid& from, const QByteArray& payload_bytes )
{
  if( m_isSharer || from != m_sharerId || m_state != State::Running )
  {
    ++m_messagesDropped;
    return;
  }
  m_lastHeardAtMsecs = now();
  bool ok = false;
  const ScreenShareFramePayload part = ScreenShareFramePayload::fromByteArray( payload_bytes, &ok );
  if( !ok )
  {
    // A part that cannot be read leaves the picture untrustworthy: the whole screen again.
    ++m_messagesDropped;
    requestKeyframe();
    return;
  }
  ++m_partsReceived;
  m_bytesReceived += static_cast<quint64>( payload_bytes.size() );

  if( part.hasFlag( ScreenShareFramePayload::Keyframe ) && part.partIndex() == 0 )
  {
    m_awaitingKeyframe = false;
    m_expectedFrameSeq = part.frameSeq();
    m_expectedPartIndex = 0;
    ++m_keyframesReceived;
    emit keyframeStarting();
  }
  else if( part.frameSeq() != m_expectedFrameSeq || part.partIndex() != m_expectedPartIndex )
  {
    // TCP keeps the order: a gap means parts were lost on a link that went away.
    ++m_partsOutOfOrder;
    requestKeyframe();
  }

  const bool draws = !m_awaitingKeyframe;
  if( !draws )
    ++m_partsBeforeKeyframe;
  if( part.hasFlag( ScreenShareFramePayload::KeepAlive ) )
    ++m_keepAlivesReceived;
  if( !ScreenShareFramePayload::isPlausibleSize( part.width(), part.height() ) )
  {
    stopAsTooLarge( part.width(), part.height() );
    return;
  }
  if( part.width() != m_width || part.height() != m_height )
  {
    m_width = part.width();
    m_height = part.height();
  }
  const bool last_part = part.hasFlag( ScreenShareFramePayload::LastPart );
  if( draws )
  {
    // The ack's offset first: an inline view decodes inside submit() and answers before it returns.
    if( last_part && mp_view )
      m_pendingAcks.insert( part.frameSeq(), m_bytesReceived );
    emit framePartReceived( part );
    if( mp_view && !mp_view->submit( part ) )
      requestKeyframe(); // the decoder is behind: nothing more drawn until a whole screen comes
  }
  // A kind this build does not know, or JPEG bytes without their tables: the picture has a hole.
  if( draws && ( part.skippedOperations() > 0 || part.hasFlag( ScreenShareFramePayload::JpegTablesOmitted ) ) )
  {
    m_skippedOperations += static_cast<quint64>( part.skippedOperations() );
    requestKeyframe();
  }

  if( last_part )
  {
    ++m_framesReceived;
    m_expectedFrameSeq = part.frameSeq() + 1;
    m_expectedPartIndex = 0;
    // Acked after decoding when drawn -- the view says when --, at once when not: the sharer's window must move, and a
    // keyframe is already asked for.
    if( !draws || !mp_view )
      acknowledge( part.frameSeq(), m_bytesReceived );
  }
  else
  {
    m_expectedFrameSeq = part.frameSeq();
    m_expectedPartIndex = static_cast<quint16>( part.partIndex() + 1 );
  }
  emit changed();
}

void ScreenShareSession::acknowledge( quint32 frame_seq, quint64 byte_offset )
{
  sendControl( m_sharerId, ScreenShareControlPayload::frameAck( frame_seq, byte_offset ), SendPriority::Media );
  ++m_acksSent;
}

void ScreenShareSession::offerPicture()
{
  if( !m_guiPartReady || m_pictureInFlight || !m_picturePending || !mp_view || m_state == State::Ended )
    return;
  m_picturePending = false;
  m_pictureInFlight = true;
  mp_host->sendToGuiPart( ScreenShareGuiMessage::picture( mp_view->picture(), mp_view->cursorPosition() ) );
}

void ScreenShareSession::onFrameDecoded( quint32 frame_seq, bool ok )
{
  if( m_ending || m_state == State::Ended )
    return;
  acknowledge( frame_seq, m_pendingAcks.take( frame_seq ) );
  if( !ok )
  {
    qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << "frame" << frame_seq << "could not be drawn --" << mp_view->lastFailure() << "-- asking for a keyframe";
    requestKeyframe();
  }
  emit changed();
}

void ScreenShareSession::setDecodingThreaded( bool threaded )
{
  m_decodingThreaded = threaded;
}

QString ScreenShareSession::pictureHash() const
{
  if( !mp_view || mp_view->picture().isNull() )
    return QString();
  const QImage& picture = mp_view->picture();
  QCryptographicHash hash( QCryptographicHash::Md5 );
  for( int y = 0; y < picture.height(); ++y )
    hash.addData( QByteArrayView( reinterpret_cast<const char*>( picture.constScanLine( y ) ), static_cast<qsizetype>( picture.width() ) * 4 ) );
  return QString::fromLatin1( hash.result().toHex() );
}

void ScreenShareSession::stopAsTooLarge( int width, int height )
{
  // **Deliberately the end, never a keyframe asked again**: a sharer that sends a picture larger than any screen
  // would send it again; the viewer stops at once, having allocated nothing.
  qCWarning( mp_host->logCategory() ) << qPrintable( objectName() ) << "the sharer's picture of" << width << "x" << height
                                      << "is larger than any screen -- stopping";
  m_hasStopReason = true;
  m_stopReason = ScreenShareControlPayload::StopReason::TooLarge;
  sendControl( m_sharerId, ScreenShareControlPayload::stop( m_stopReason ), SendPriority::Chat );
  endLater( PluginSessionControlPayload::Reason::Error );
}

void ScreenShareSession::requestKeyframe()
{
  if( m_awaitingKeyframe )
    return; // asked already: the keyframe is on its way
  m_awaitingKeyframe = true;
  sendControl( m_sharerId, ScreenShareControlPayload::keyframeRequest(), SendPriority::Media );
  ++m_keyframeRequestsSent;
}

void ScreenShareSession::sendControl( const QUuid& to, const ScreenShareControlPayload& control, SendPriority priority )
{
  mp_host->sendTo( to, packScreenShareMessage( ScreenShareMessage::Control, control.toByteArray() ), DeliveryClass::Fresh, 0, priority );
}

void ScreenShareSession::sendPause( const QUuid& to )
{
  // Bounded: a pause can last for minutes, and a lost one would leave the viewer reading a still screen for a paused
  // one or the reverse. Worth delivering as long as the viewer would wait for anything at all.
  mp_host->sendTo( to, packScreenShareMessage( ScreenShareMessage::Control, ScreenShareControlPayload::pause( m_paused ).toByteArray() ),
                   DeliveryClass::Bounded, static_cast<quint32>( m_config.silenceTimeoutSecs ) * 1000u, SendPriority::Chat );
}

void ScreenShareSession::sendStop( const QUuid& to, ScreenShareControlPayload::StopReason reason, bool bounded )
{
  if( !bounded )
  {
    sendControl( to, ScreenShareControlPayload::stop( reason ), SendPriority::Chat );
    return;
  }
  // As the Offer: a viewer whose session starts a moment after this one would lose a Fresh datum, and with it why.
  mp_host->sendTo( to, packScreenShareMessage( ScreenShareMessage::Control, ScreenShareControlPayload::stop( reason ).toByteArray() ),
                   DeliveryClass::Bounded, static_cast<quint32>( m_config.offerTimeoutSecs ) * 1000u, SendPriority::Chat );
}

QList<QUuid> ScreenShareSession::watchingViewers() const
{
  QList<QUuid> watching;
  for( const ScreenShareViewer& viewer : m_viewers )
  {
    if( viewer.state == ScreenShareViewer::State::Watching )
      watching.append( viewer.userId );
  }
  return watching;
}

bool ScreenShareSession::canSendTo( const QUuid& viewer_id ) const
{
  const auto it = m_viewers.constFind( viewer_id );
  if( it == m_viewers.constEnd() || it->state != ScreenShareViewer::State::Watching || !it->direct || m_ending )
    return false;
  if( it->framesInFlight() == 0 )
    return true; // one frame always allowed, whatever its size
  return it->framesInFlight() < m_config.framesInFlight && it->bytesInFlight() < static_cast<quint64>( m_config.maxBytesInFlight );
}

bool ScreenShareSession::isKeyframeDue( const QUuid& viewer_id ) const
{
  const auto it = m_viewers.constFind( viewer_id );
  return it != m_viewers.constEnd() && it->keyframeDue;
}

quint32 ScreenShareSession::sendFrame( const QUuid& viewer_id, const QList<ScreenShareOperation>& operations, bool keyframe, const QPoint& cursor )
{
  auto it = m_viewers.find( viewer_id );
  if( it == m_viewers.end() || it->state != ScreenShareViewer::State::Watching || m_ending )
    return 0;
  ScreenShareViewer& viewer = it.value();
  const quint32 frame_seq = ++viewer.lastFrameSeq;
  quint8 flags = keyframe ? ScreenShareFramePayload::Keyframe : 0;
  const bool keep_alive = operations.isEmpty() && !keyframe;
  if( keep_alive )
    flags |= ScreenShareFramePayload::KeepAlive;
  const QList<ScreenShareFramePayload> parts = ScreenShareFrameParts::split( frame_seq, flags, QSize( m_width, m_height ), cursor, operations, m_config.maxPartBytes );
  for( const ScreenShareFramePayload& part : parts )
  {
    const QByteArray part_bytes = part.toByteArray();
    mp_host->sendTo( viewer_id, packScreenShareMessage( ScreenShareMessage::Frame, part_bytes ), DeliveryClass::Fresh, 0, SendPriority::Media );
    viewer.bytesSent += static_cast<quint64>( part_bytes.size() );
    m_frameBytesSent += static_cast<quint64>( part_bytes.size() );
    ++m_partsSent;
  }
  viewer.inFlight.append( { frame_seq, viewer.bytesSent } );
  viewer.lastSentAtMsecs = now();
  viewer.lastCursor = cursor;
  if( keyframe )
  {
    viewer.keyframeDue = false;
    ++m_keyframesSent;
  }
  if( keep_alive )
    ++m_keepAlivesSent;
  else
    ++m_framesSent;
  emit changed();
  return frame_seq;
}

void ScreenShareSession::tick()
{
  if( !m_started || m_state == State::Ended || m_ending )
    return;
  const qint64 now_msecs = now();
  if( m_isSharer && m_awaitingCapture )
  {
    // **Bounds the GUI part's making, not the person**: the part asks for the capture and answers at once; the
    // portal's picker comes after, its frames when the person has chosen, the share open on keep-alives meanwhile.
    if( now_msecs - m_startedAtMsecs > m_config.offerTimeoutSecs * 1000LL )
    {
      m_awaitingCapture = false;
      qCWarning( mp_host->logCategory() ) << qPrintable( objectName() ) << "no screen capture from the interface in" << m_config.offerTimeoutSecs << "s";
      beginSharing( nullptr, QStringLiteral( "the interface did not start the capture" ) );
    }
    return;
  }
  if( m_isSharer )
  {
    for( ScreenShareViewer& viewer : m_viewers )
    {
      switch( viewer.state )
      {
      case ScreenShareViewer::State::Invited:
        if( now_msecs - viewer.invitedAtMsecs > m_config.offerTimeoutSecs * 1000LL )
          letViewerGo( viewer, ScreenShareControlPayload::StopReason::Timeout, true );
        break;
      case ScreenShareViewer::State::Watching:
        if( viewer.framesInFlight() > 0 && now_msecs - viewer.lastProgressAtMsecs > m_config.ackTimeoutSecs * 1000LL )
        {
          if( !viewer.ackTimeoutKeyframeSent )
          {
            // Silent past the timeout: its window starts again with a keyframe; silent past it once more, it is let go.
            ++m_ackTimeouts;
            viewer.ackTimeoutKeyframeSent = true;
            viewer.inFlight.clear();
            viewer.bytesAcked = viewer.bytesSent;
            viewer.keyframeDue = true;
            viewer.lastProgressAtMsecs = now_msecs;
          }
          else
          {
            letViewerGo( viewer, ScreenShareControlPayload::StopReason::AckTimeout, true );
          }
        }
        else if( now_msecs - viewer.lastSentAtMsecs >= m_config.keepAliveSecs * 1000LL && canSendTo( viewer.userId ) && !m_encoding.contains( viewer.userId ) )
        {
          sendFrame( viewer.userId, {}, false, viewer.lastCursor );
        }
        break;
      case ScreenShareViewer::State::Left:
        break;
      }
    }
    endIfNobodyLeft();
    return;
  }

  if( m_state == State::Starting && now_msecs - m_startedAtMsecs > m_config.offerTimeoutSecs * 1000LL )
  {
    m_hasStopReason = true;
    m_stopReason = ScreenShareControlPayload::StopReason::Timeout;
    endLater( PluginSessionControlPayload::Reason::Error );
  }
  else if( m_state == State::Running && now_msecs - m_lastHeardAtMsecs > m_config.silenceTimeoutSecs * 1000LL )
  {
    m_hasStopReason = true;
    m_stopReason = ScreenShareControlPayload::StopReason::Timeout;
    sendControl( m_sharerId, ScreenShareControlPayload::stop( m_stopReason ), SendPriority::Chat );
    endLater( PluginSessionControlPayload::Reason::Error );
  }
}

void ScreenShareSession::letViewerGo( ScreenShareViewer& viewer, ScreenShareControlPayload::StopReason reason, bool tell_it )
{
  if( viewer.state == ScreenShareViewer::State::Left )
    return;
  if( tell_it )
    sendStop( viewer.userId, reason, viewer.state == ScreenShareViewer::State::Invited );
  if( reason == ScreenShareControlPayload::StopReason::AckTimeout )
    ++m_ackTimeouts;
  viewer.state = ScreenShareViewer::State::Left;
  viewer.inFlight.clear();
  m_encoding.remove( viewer.userId );
  if( mp_encoder != nullptr )
  {
    ScreenShareEncodeWorker* encoder = mp_encoder;
    const QUuid viewer_id = viewer.userId;
    QMetaObject::invokeMethod( encoder, [ encoder, viewer_id ]() { encoder->removeViewer( viewer_id ); } );
  }
  m_hasStopReason = true;
  m_stopReason = reason;
  qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << "viewer" << qPrintable( viewer.userId.toString( QUuid::WithoutBraces ) ) << "left --" << stopReasonWord( reason );
  emit changed();
}

void ScreenShareSession::endIfNobodyLeft()
{
  if( m_ending )
    return;
  const bool someone_left = std::any_of( m_viewers.cbegin(), m_viewers.cend(), []( const ScreenShareViewer& viewer ) { return viewer.state != ScreenShareViewer::State::Left; } );
  if( someone_left )
    return;
  endLater( m_stopReason == ScreenShareControlPayload::StopReason::User ? PluginSessionControlPayload::Reason::Ended : PluginSessionControlPayload::Reason::Error );
}

void ScreenShareSession::stop()
{
  if( m_ending || m_state == State::Ended )
    return;
  m_hasStopReason = true;
  m_stopReason = ScreenShareControlPayload::StopReason::User;
  if( m_isSharer )
  {
    for( ScreenShareViewer& viewer : m_viewers )
    {
      if( viewer.state != ScreenShareViewer::State::Left )
        letViewerGo( viewer, ScreenShareControlPayload::StopReason::User, true );
    }
  }
  else
  {
    sendControl( m_sharerId, ScreenShareControlPayload::stop( ScreenShareControlPayload::StopReason::User ), SendPriority::Chat );
  }
  endLater( PluginSessionControlPayload::Reason::Ended );
}

void ScreenShareSession::onParticipantPresenceChanged( const QUuid& participant, bool online )
{
  if( online || m_ending )
    return;
  if( m_isSharer )
  {
    auto it = m_viewers.find( participant );
    if( it != m_viewers.end() )
    {
      letViewerGo( it.value(), ScreenShareControlPayload::StopReason::Timeout, false );
      endIfNobodyLeft();
    }
  }
  else if( participant == m_sharerId )
  {
    m_hasStopReason = true;
    m_stopReason = ScreenShareControlPayload::StopReason::Timeout;
    endLater( PluginSessionControlPayload::Reason::Error );
  }
}

void ScreenShareSession::onParticipantPathChanged( const QUuid& participant, const PluginParticipantPath& path )
{
  // Frames go on a direct link only: through a relay they would be a third person's bandwidth.
  auto it = m_viewers.find( participant );
  if( it != m_viewers.end() )
  {
    it->direct = path.kind == PluginParticipantPath::Kind::Direct;
    emit changed();
  }
}

void ScreenShareSession::onDeliveryFailed( quint32 sequence )
{
  // Only the Offer is Bounded: never taken in its time, that viewer is gone.
  for( ScreenShareViewer& viewer : m_viewers )
  {
    if( viewer.state == ScreenShareViewer::State::Invited && viewer.offerSequence == sequence && sequence != 0 )
      letViewerGo( viewer, ScreenShareControlPayload::StopReason::Timeout, false );
  }
  endIfNobodyLeft();
}

void ScreenShareSession::onSuspended()
{
  m_tickTimer.stop(); // a live mode is never suspended; nothing to keep
}

void ScreenShareSession::onEnded( PluginSessionControlPayload::Reason reason )
{
  Q_UNUSED( reason )
  m_tickTimer.stop();
  m_awaitingCapture = false;
  stopEncoder();
  if( m_captureRequested )
    mp_host->sendToGuiPart( ScreenShareGuiMessage::stopCapture() ); // the system's recording sign goes at once, not with the part
  setState( State::Ended );
}

void ScreenShareSession::setState( State state )
{
  if( m_state == state )
    return;
  m_state = state;
  emit changed();
}

void ScreenShareSession::endLater( PluginSessionControlPayload::Reason reason )
{
  if( m_ending )
    return;
  m_ending = true;
  m_tickTimer.stop();
  m_captureTimer.stop();
  QTimer::singleShot( 0, this, [ this, reason ]() { mp_host->end( reason ); } );
}

QString ScreenShareSession::role() const
{
  return m_isSharer ? QStringLiteral( "sharer" ) : QStringLiteral( "viewer" );
}

QString ScreenShareSession::state() const
{
  switch( m_state )
  {
  case State::Starting: return QStringLiteral( "starting" );
  case State::Running: return QStringLiteral( "running" );
  case State::Ended: return QStringLiteral( "ended" );
  }
  return QString();
}

QString ScreenShareSession::stopReasonWord( ScreenShareControlPayload::StopReason reason )
{
  switch( reason )
  {
  case ScreenShareControlPayload::StopReason::User: return QStringLiteral( "user" );
  case ScreenShareControlPayload::StopReason::Timeout: return QStringLiteral( "timeout" );
  case ScreenShareControlPayload::StopReason::CaptureFailed: return QStringLiteral( "captureFailed" );
  case ScreenShareControlPayload::StopReason::AckTimeout: return QStringLiteral( "ackTimeout" );
  case ScreenShareControlPayload::StopReason::CaptureRefused: return QStringLiteral( "captureRefused" );
  case ScreenShareControlPayload::StopReason::TooLarge: return QStringLiteral( "tooLarge" );
  case ScreenShareControlPayload::StopReason::NumStopReasons: break;
  }
  return QString();
}

QVariantMap ScreenShareSession::operationCounts() const
{
  QVariantMap counts;
  if( !mp_view )
    return counts;
  const QHash<int, quint64>& applied = mp_view->operationsApplied();
  const auto count = [ &applied ]( ScreenShareOperation::Kind kind ) { return static_cast<qulonglong>( applied.value( static_cast<int>( kind ), 0 ) ); };
  counts.insert( QStringLiteral( "fill" ), count( ScreenShareOperation::Kind::Fill ) );
  counts.insert( QStringLiteral( "image" ), count( ScreenShareOperation::Kind::Image ) );
  counts.insert( QStringLiteral( "cacheRef" ), count( ScreenShareOperation::Kind::CacheRef ) );
  counts.insert( QStringLiteral( "copy" ), count( ScreenShareOperation::Kind::Copy ) );
  counts.insert( QStringLiteral( "cursorShape" ), count( ScreenShareOperation::Kind::CursorShape ) );
  return counts;
}

QString ScreenShareSession::stopReason() const
{
  return m_hasStopReason ? stopReasonWord( m_stopReason ) : QString();
}

QVariantList ScreenShareSession::viewers() const
{
  QVariantList list;
  for( const ScreenShareViewer& viewer : m_viewers )
  {
    QString state;
    switch( viewer.state )
    {
    case ScreenShareViewer::State::Invited: state = QStringLiteral( "invited" ); break;
    case ScreenShareViewer::State::Watching: state = QStringLiteral( "watching" ); break;
    case ScreenShareViewer::State::Left: state = QStringLiteral( "left" ); break;
    }
    list.append( QVariantMap{
      { QStringLiteral( "userId" ), viewer.userId.toString( QUuid::WithoutBraces ) },
      { QStringLiteral( "state" ), state },
      { QStringLiteral( "direct" ), viewer.direct },
      { QStringLiteral( "framesInFlight" ), viewer.framesInFlight() },
      { QStringLiteral( "bytesInFlight" ), static_cast<qulonglong>( viewer.bytesInFlight() ) },
      { QStringLiteral( "lastFrameSeq" ), viewer.lastFrameSeq },
      { QStringLiteral( "lastAckedFrameSeq" ), viewer.lastAckedFrameSeq },
      { QStringLiteral( "keyframeDue" ), viewer.keyframeDue },
    } );
  }
  return list;
}

bool ScreenShareSession::isSessionOptionOn( const QString& option_id ) const
{
  if( option_id == c_optimizeForVideoOption )
    return m_optimizeForVideo;
  if( option_id == c_pauseOption )
    return m_isSharer && m_paused; // a viewer's paused is the sharer's word, not a switch of its own
  return false;
}

void ScreenShareSession::setSessionOption( const QString& option_id, bool on )
{
  if( !m_isSharer )
    return; // a viewer has nothing to optimize or pause
  if( option_id == c_pauseOption )
  {
    setPaused( on );
    return;
  }
  if( option_id != c_optimizeForVideoOption || on == m_optimizeForVideo )
    return;
  m_optimizeForVideo = on;
  if( ScreenShareEncodeWorker* encoder = mp_encoder )
    QMetaObject::invokeMethod( encoder, [ encoder, on ]() { encoder->setOptimizeForVideo( on ); } );
  const int frames_per_second = framesPerSecond();
  qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << ( on ? "optimizes for video:" : "back from video:" ) << frames_per_second << "frames a second";
  m_captureTimer.setInterval( 1000 / frames_per_second ); // the capture ticks are the one pace of the captures
  emit changed();
}

void ScreenShareSession::setPaused( bool paused )
{
  if( paused == m_paused || m_ending || m_state == State::Ended )
    return;
  m_paused = paused;
  if( m_paused && m_videoFound )
  {
    m_videoFound = false;
    m_captureTimer.setInterval( 1000 / framesPerSecond() );
  }
  // Queued behind any frame being encoded: the frames after the resume start from empty.
  if( ScreenShareEncodeWorker* encoder = mp_encoder; m_paused && encoder != nullptr )
    QMetaObject::invokeMethod( encoder, [ encoder ]() { encoder->resetVideoDetection(); } );
  qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << ( m_paused ? "pauses the share" : "resumes the share" );
  // An invited viewer hears it with its Ready, if the pause is still on then.
  for( const QUuid& viewer_id : watchingViewers() )
    sendPause( viewer_id );
  if( !m_paused )
    pumpFrames(); // what changed meanwhile goes at once
  emit changed();
}

int ScreenShareSession::framesPerSecond() const noexcept
{
  return std::max( 1, m_optimizeForVideo || m_videoFound ? m_config.videoFramesPerSecond : m_config.maxFramesPerSecond );
}

QVariantMap ScreenShareSession::stats() const
{
  if( m_isSharer )
  {
    return {
      { QStringLiteral( "framesSent" ), static_cast<qulonglong>( m_framesSent ) },
      { QStringLiteral( "partsSent" ), static_cast<qulonglong>( m_partsSent ) },
      { QStringLiteral( "frameBytesSent" ), static_cast<qulonglong>( m_frameBytesSent ) },
      { QStringLiteral( "keyframesSent" ), static_cast<qulonglong>( m_keyframesSent ) },
      { QStringLiteral( "keepAlivesSent" ), static_cast<qulonglong>( m_keepAlivesSent ) },
      { QStringLiteral( "acksReceived" ), static_cast<qulonglong>( m_acksReceived ) },
      { QStringLiteral( "keyframeRequestsReceived" ), static_cast<qulonglong>( m_keyframeRequestsReceived ) },
      { QStringLiteral( "ackTimeouts" ), static_cast<qulonglong>( m_ackTimeouts ) },
      { QStringLiteral( "messagesDropped" ), static_cast<qulonglong>( m_messagesDropped ) },
      { QStringLiteral( "encodes" ), static_cast<qulonglong>( m_encodes ) },
      { QStringLiteral( "encodeMsecsAverage" ), m_encodes > 0 ? static_cast<double>( m_encodeMsecsTotal ) / static_cast<double>( m_encodes ) : 0.0 },
      { QStringLiteral( "encoder" ), m_encoderStats },
      { QStringLiteral( "captureFailure" ), m_captureFailure },
      { QStringLiteral( "framesPerSecond" ), framesPerSecond() },
      { QStringLiteral( "optimizeForVideo" ), m_optimizeForVideo },
      { QStringLiteral( "videoFound" ), m_videoFound },
      { QStringLiteral( "paused" ), m_paused },
    };
  }
  return {
    { QStringLiteral( "partsReceived" ), static_cast<qulonglong>( m_partsReceived ) },
    { QStringLiteral( "framesReceived" ), static_cast<qulonglong>( m_framesReceived ) },
    { QStringLiteral( "frameBytesReceived" ), static_cast<qulonglong>( m_bytesReceived ) },
    { QStringLiteral( "keyframesReceived" ), static_cast<qulonglong>( m_keyframesReceived ) },
    { QStringLiteral( "keepAlivesReceived" ), static_cast<qulonglong>( m_keepAlivesReceived ) },
    { QStringLiteral( "acksSent" ), static_cast<qulonglong>( m_acksSent ) },
    { QStringLiteral( "keyframeRequestsSent" ), static_cast<qulonglong>( m_keyframeRequestsSent ) },
    { QStringLiteral( "partsOutOfOrder" ), static_cast<qulonglong>( m_partsOutOfOrder ) },
    { QStringLiteral( "partsBeforeKeyframe" ), static_cast<qulonglong>( m_partsBeforeKeyframe ) },
    { QStringLiteral( "skippedOperations" ), static_cast<qulonglong>( m_skippedOperations ) },
    { QStringLiteral( "messagesDropped" ), static_cast<qulonglong>( m_messagesDropped ) },
    { QStringLiteral( "framesDecoded" ), static_cast<qulonglong>( mp_view ? mp_view->framesDecoded() : 0 ) },
    { QStringLiteral( "decodeFailures" ), static_cast<qulonglong>( mp_view ? mp_view->decodeFailures() : 0 ) },
    { QStringLiteral( "cacheHits" ), static_cast<qulonglong>( mp_view ? mp_view->cacheHits() : 0 ) },
    { QStringLiteral( "cachedTiles" ), mp_view ? mp_view->cachedTiles() : 0 },
    { QStringLiteral( "operations" ), operationCounts() },
    { QStringLiteral( "paused" ), m_paused },
  };
}
