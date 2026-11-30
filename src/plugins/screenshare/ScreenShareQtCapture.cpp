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

#include "ScreenShareQtCapture.h"

#include <QCoreApplication>
#include <QCursor>
#include <QGuiApplication>
#include <QLoggingCategory>
#include <QMediaCaptureSession>
#include <QScreen>
#include <QScreenCapture>
#include <QTimer>
#include <QVideoFrame>
#include <QVideoSink>

#include <algorithm>

#if defined( Q_OS_MACOS )
#include <CoreGraphics/CoreGraphics.h>
#endif

namespace
{

Q_LOGGING_CATEGORY( lcScreenShareCapture, "beebeep.plugins.screenshare.capture" )

/** How often the pointer's position is read on the GUI thread. */
constexpr int c_cursorPollMsecs = 33;

} // namespace

ScreenShareQtCapture::ScreenShareQtCapture( int max_frames_per_second, std::shared_ptr<ScreenShareCaptureFrames> frames, QObject* parent )
  : QObject( parent )
  , m_maxFramesPerSecond( std::max( 1, max_frames_per_second ) )
  , mp_frames( std::move( frames ) )
{
  setObjectName( QStringLiteral( "ScreenShareQtCapture" ) );
}

ScreenShareQtCapture::~ScreenShareQtCapture()
{
  if( !mp_capture.isNull() )
    mp_capture->stop();
}

bool ScreenShareQtCapture::readsThePointer( QStringView platform_name ) noexcept
{
  return !platform_name.startsWith( u"wayland" ) && platform_name != u"cocoa";
}

bool ScreenShareQtCapture::start( QString* error )
{
  QString failure;
  if( qobject_cast<QGuiApplication*>( QCoreApplication::instance() ) == nullptr )
    failure = QStringLiteral( "no screen in an instance without a window system" );
  QScreen* screen = nullptr;
  if( failure.isEmpty() )
  {
    screen = QGuiApplication::screenAt( QCursor::pos() );
    if( screen == nullptr )
      screen = QGuiApplication::primaryScreen();
    if( screen == nullptr )
      failure = QStringLiteral( "no screen" );
  }
  if( !failure.isEmpty() )
  {
    mp_frames->setFailure( failure, false );
    if( error != nullptr )
      *error = failure;
    return false;
  }
  mp_frames->setTitle( screen->name() );

  auto* capture = new QScreenCapture( this );
  auto* session = new QMediaCaptureSession( this );
  auto* sink = new QVideoSink( this );
  mp_capture = capture;
  session->setScreenCapture( capture );
  session->setVideoSink( sink );
  capture->setScreen( screen );
  capture->setMaximumFrameRate( static_cast<qreal>( m_maxFramesPerSecond ) );

  const std::shared_ptr<ScreenShareCaptureFrames> frames = mp_frames;
  connect( sink, &QVideoSink::videoFrameChanged, sink, [ frames ]( const QVideoFrame& frame ) { frames->setFrame( frame ); }, Qt::DirectConnection );
  connect( capture, &QScreenCapture::errorOccurred, this, [ frames ]( QScreenCapture::Error code, const QString& text ) {
    bool refused = false;
#if defined( Q_OS_MACOS )
    // Qt names no permission (its error reads "unable to find selected QScreen"): the system says whether it is that.
    refused = !CGPreflightScreenCaptureAccess();
#endif
    qCWarning( lcScreenShareCapture ) << "capture error" << code << text << ( refused ? "-- the system's Screen Recording permission is not granted" : "" );
    frames->setFailure( refused ? QStringLiteral( "the system does not allow BeeBEEP to record the screen" ) : text, refused );
  } );

  // The pointer, on this thread: in the captured screen's device pixels, (-1, -1) off it -- and
  // always off it on Wayland, which tells no client where the pointer is, and on macOS, whose frames hold it.
  if( readsThePointer( QGuiApplication::platformName() ) )
  {
    auto* cursor_timer = new QTimer( this );
    cursor_timer->setInterval( c_cursorPollMsecs );
    QPointer<QScreen> captured = screen;
    connect( cursor_timer, &QTimer::timeout, this, [ frames, captured ]() {
      QPoint position( -1, -1 );
      if( !captured.isNull() )
      {
        const QPoint global = QCursor::pos( captured.data() );
        if( captured->geometry().contains( global ) )
        {
          const QPoint local = global - captured->geometry().topLeft();
          const qreal ratio = captured->devicePixelRatio();
          position = QPoint( static_cast<int>( local.x() * ratio ), static_cast<int>( local.y() * ratio ) );
        }
      }
      frames->setCursor( position );
    } );
    cursor_timer->start();
  }

  capture->setActive( true );
  if( capture->error() != QScreenCapture::NoError )
  {
    mp_frames->setFailure( capture->errorString(), mp_frames->refused() );
    if( error != nullptr )
      *error = mp_frames->failure();
    return false;
  }
  qCDebug( lcScreenShareCapture ) << "capturing screen" << screen->name() << screen->geometry() << "at most" << m_maxFramesPerSecond << "frames a second";
  return true;
}
