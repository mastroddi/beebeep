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


#include "QtWindowFrameGrabber.h"
#include "Log.h"

#include <QGuiApplication>
#include <QMediaCaptureSession>
#include <QTimer>
#include <QVideoFrame>
#include <QVideoSink>
#include <QWindow>
#include <QWindowCapture>

#include <memory>

QtWindowFrameGrabber::QtWindowFrameGrabber( QObject* parent )
  : QObject( parent )
{
  setObjectName( QStringLiteral( "QtWindowFrameGrabber" ) );
}

bool QtWindowFrameGrabber::isAvailable()
{
#if defined( Q_OS_MACOS )
  // Qt Multimedia takes a QWindow's id for an NSView, whatever the platform.
  return QGuiApplication::platformName() == QLatin1String( "cocoa" );
#else
  // Qt Multimedia takes X11 for its capture on an X11 session, whatever the platform.
  const bool x11_session = qEnvironmentVariable( "XDG_SESSION_TYPE" ).compare( QLatin1String( "x11" ), Qt::CaseInsensitive ) == 0;
  return !x11_session || QGuiApplication::platformName() == QLatin1String( "xcb" );
#endif
}

QList<ScreenshotWindow> QtWindowFrameGrabber::windows()
{
  m_listed.clear();
  if( !isAvailable() )
    return {};
  QList<QCapturableWindow> own;
  for( QWindow* window : QGuiApplication::topLevelWindows() )
  {
    if( window->isVisible() )
      own.append( QCapturableWindow( window ) );
  }
  QList<ScreenshotWindow> result;
  for( const QCapturableWindow& window : QWindowCapture::capturableWindows() )
  {
    if( !window.isValid() || window.description().trimmed().isEmpty() || own.contains( window ) )
      continue;
    result.append( ScreenshotWindow{ QString::number( m_listed.size() ), window.description().trimmed() } );
    m_listed.append( window );
  }
  return result;
}

void QtWindowFrameGrabber::grab( const QString& window_id, std::function<void( const QImage& picture, const QString& error )> done )
{
  bool ok = false;
  const int index = window_id.toInt( &ok );
  if( !ok || index < 0 || index >= m_listed.size() )
  {
    done( QImage(), QStringLiteral( "no such window" ) );
    return;
  }
  grab( m_listed.at( index ), std::move( done ) );
}

void QtWindowFrameGrabber::grab( const QCapturableWindow& window, std::function<void( const QImage& picture, const QString& error )> done )
{
  if( !isAvailable() )
  {
    done( QImage(), QStringLiteral( "no window can be grabbed under the %1 platform of an X11 session" ).arg( QGuiApplication::platformName() ) );
    return;
  }
  if( window == QCapturableWindow() || !QWindowCapture::capturableWindows().contains( window ) )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "refuses a window that is not listed any more"; // never its title: another program's, a person's own
    done( QImage(), QStringLiteral( "the window is gone" ) );
    return;
  }
  // Everything of this grab hangs on holder and goes with it.
  QObject* holder = new QObject( this );
  auto* session = new QMediaCaptureSession( holder );
  auto* capture = new QWindowCapture( holder );
  auto* sink = new QVideoSink( holder );
  session->setWindowCapture( capture );
  session->setVideoSink( sink );
  capture->setWindow( window );

  auto answer = std::make_shared<std::function<void( const QImage&, const QString& )>>(
    [ holder, capture, done = std::move( done ) ]( const QImage& picture, const QString& error ) mutable {
      if( !done )
        return; // answered once already
      auto answer_now = std::move( done );
      done = nullptr;
      capture->stop();
      holder->deleteLater();
      answer_now( picture, error );
    } );
  connect( sink, &QVideoSink::videoFrameChanged, holder, [ this, answer ]( const QVideoFrame& frame ) {
    if( !frame.isValid() )
      return;
    const QImage picture = frame.toImage();
    if( picture.isNull() )
    {
      qCWarning( lcUi ) << qPrintable( objectName() ) << "got a frame it cannot convert, format" << frame.pixelFormat();
      ( *answer )( QImage(), QStringLiteral( "a frame that cannot be converted" ) );
      return;
    }
    ( *answer )( picture.convertToFormat( QImage::Format_RGB32 ), QString() );
  } );
  connect( capture, &QWindowCapture::errorOccurred, holder, [ answer ]( QWindowCapture::Error, const QString& error ) {
    ( *answer )( QImage(), error );
  } );
  QTimer::singleShot( m_timeoutMsecs, holder, [ answer ] {
    ( *answer )( QImage(), QStringLiteral( "no frame" ) );
  } );
  capture->start();
}
