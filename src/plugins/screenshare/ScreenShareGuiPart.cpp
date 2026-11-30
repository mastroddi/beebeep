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

#include "ScreenShareGuiPart.h"
#include "PluginGuiLink.h"
#include "ScreenShareCaptureHandle.h"
#include "ScreenShareGuiMessage.h"
#if defined( BEEBEEP_SCREENSHARE_QT_CAPTURE )
#include "ScreenShareQtCapture.h"
#endif

#include <QLoggingCategory>
#include <QVideoFrame>

namespace
{

Q_LOGGING_CATEGORY( lcScreenShareGuiPart, "beebeep.plugins.screenshare.gui" )

} // namespace

ScreenShareGuiPart::ScreenShareGuiPart( PluginGuiLink* link, QObject* parent )
  : QObject( parent )
  , mp_link( link )
  , m_captureStarter( &ScreenShareGuiPart::qtCapture )
{
  setObjectName( QStringLiteral( "ScreenShareGuiPart" ) );
  mp_link->setSessionMessageReceiver( [ this ]( const QVariant& message ) { onSessionMessage( message ); } );
  mp_link->sendToSession( ScreenShareGuiMessage::ready() );
}

ScreenShareGuiPart::~ScreenShareGuiPart()
{
  mp_link->setSessionMessageReceiver( {} );
  if( mp_capture != nullptr )
  {
    qCDebug( lcScreenShareGuiPart ) << qPrintable( objectName() ) << "deleted while capturing: the share is told";
    mp_frames->setFailure( QStringLiteral( "the screen capture ended with BeeBEEP's window side" ), false );
  }
}

void ScreenShareGuiPart::setCaptureStarter( CaptureStarter starter )
{
  m_captureStarter = std::move( starter );
}

std::unique_ptr<QObject> ScreenShareGuiPart::qtCapture( int frames_per_second, const std::shared_ptr<ScreenShareCaptureFrames>& frames, QString* error )
{
#if defined( BEEBEEP_SCREENSHARE_QT_CAPTURE )
  auto capture = std::make_unique<ScreenShareQtCapture>( frames_per_second, frames );
  if( !capture->start( error ) )
    return nullptr;
  return capture;
#else
  Q_UNUSED( frames_per_second )
  const QString failure = QStringLiteral( "no screen capture in this build" );
  frames->setFailure( failure, false );
  if( error != nullptr )
    *error = failure;
  return nullptr;
#endif
}

void ScreenShareGuiPart::onSessionMessage( const QVariant& message )
{
  switch( ScreenShareGuiMessage::kindOf( message ) )
  {
  case ScreenShareGuiMessage::Kind::StartCapture:
    startCapture( ScreenShareGuiMessage::framesPerSecond( message ) );
    break;
  case ScreenShareGuiMessage::Kind::StopCapture:
    stopCapture();
    break;
  case ScreenShareGuiMessage::Kind::Picture:
    showPicture( ScreenShareGuiMessage::pictureOf( message ), ScreenShareGuiMessage::cursorOf( message ) );
    break;
  default:
    qCWarning( lcScreenShareGuiPart ) << qPrintable( objectName() ) << "ignores a message it does not know:" << message;
    break;
  }
}

void ScreenShareGuiPart::startCapture( int frames_per_second )
{
  if( mp_capture != nullptr )
    return; // asked once already: the session has its handle
  auto frames = std::make_shared<ScreenShareCaptureFrames>();
  QString error;
  mp_capture = m_captureStarter ? m_captureStarter( frames_per_second, frames, &error ) : nullptr;
  ScreenShareCaptureHandle handle;
  if( mp_capture != nullptr )
  {
    mp_frames = frames;
    handle.frames = frames;
  }
  else
  {
    handle.error = error.isEmpty() ? frames->failure() : error;
    handle.refused = frames->refused();
  }
  mp_link->sendToSession( QVariant::fromValue( handle ) );
}

void ScreenShareGuiPart::stopCapture()
{
  mp_capture.reset(); // asked by the share: no failure
  mp_frames.reset();
}

QObject* ScreenShareGuiPart::mirror() const
{
  return mp_link->state();
}

void ScreenShareGuiPart::setVideoSink( QVideoSink* sink )
{
  if( mp_videoSink.data() == sink )
    return;
  mp_videoSink = sink;
  if( !mp_videoSink.isNull() )
  {
    if( !m_heldPicture.isNull() )
    {
      mp_videoSink->setVideoFrame( QVideoFrame( m_heldPicture ) ); // the window opened after the first pictures: the newest at once
      m_heldPicture = QImage();
    }
    else if( m_picturesShown > 0 )
    {
      mp_link->sendToSession( ScreenShareGuiMessage::ready() ); // a new window: the session's newest picture again
    }
  }
  emit videoSinkChanged();
}

void ScreenShareGuiPart::showPicture( const QImage& picture, const QPoint& cursor )
{
  if( !picture.isNull() )
  {
    ++m_picturesShown;
    m_pictureSize = picture.size();
    m_cursor = cursor;
    if( !mp_videoSink.isNull() )
    {
      mp_videoSink->setVideoFrame( QVideoFrame( picture ) );
      m_heldPicture = QImage();
    }
    else
    {
      m_heldPicture = picture;
    }
    emit pictureChanged();
  }
  mp_link->sendToSession( ScreenShareGuiMessage::shown() );
}
