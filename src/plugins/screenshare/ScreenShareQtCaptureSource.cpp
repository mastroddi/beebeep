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

#include "ScreenShareQtCaptureSource.h"

#include <QLoggingCategory>
#include <QVideoFrame>
#include <QVideoFrameFormat>

namespace
{

Q_LOGGING_CATEGORY( lcScreenShareCaptureSource, "beebeep.plugins.screenshare.capture" )

} // namespace

ScreenShareQtCaptureSource::ScreenShareQtCaptureSource( std::shared_ptr<ScreenShareCaptureFrames> frames )
  : mp_frames( std::move( frames ) )
{
}

bool ScreenShareQtCaptureSource::start( QString* error )
{
  const QString failure = mp_frames->failure();
  if( failure.isEmpty() )
    return true;
  if( error != nullptr )
    *error = failure;
  return false;
}

QImage ScreenShareQtCaptureSource::newestFrame()
{
  quint64 serial = 0;
  QVideoFrame frame = mp_frames->newestFrame( &serial );
  if( serial == m_lastSerial || !frame.isValid() )
    return m_lastImage; // nothing new: a still screen sends no frame on some platforms
  m_lastSerial = serial;
  const QImage::Format format = QVideoFrameFormat::imageFormatFromPixelFormat( frame.pixelFormat() );
  if( format == QImage::Format_Invalid )
  {
    // Not an RGB layout (a YUV frame): the one conversion Qt offers, logged since it is the slow path.
    qCWarning( lcScreenShareCaptureSource ) << "frames of pixel format" << frame.pixelFormat() << "converted by QVideoFrame::toImage()";
    m_lastImage = frame.toImage().convertToFormat( QImage::Format_RGB32 );
    return m_lastImage;
  }
  if( !frame.map( QVideoFrame::ReadOnly ) )
    return m_lastImage;
  m_lastImage = QImage( frame.bits( 0 ), frame.width(), frame.height(), frame.bytesPerLine( 0 ), format ).convertToFormat( QImage::Format_RGB32 );
  if( m_lastImage.constBits() == frame.bits( 0 ) )
    m_lastImage = m_lastImage.copy(); // the same format: a deep copy before the frame goes back
  frame.unmap();
  return m_lastImage;
}

QPoint ScreenShareQtCaptureSource::cursorPosition() const
{
  return mp_frames->cursor();
}

QImage ScreenShareQtCaptureSource::cursorShape( QPoint* hot_spot ) const
{
  if( hot_spot != nullptr )
    *hot_spot = QPoint();
  return QImage();
}

QString ScreenShareQtCaptureSource::title() const
{
  return mp_frames->title();
}

QString ScreenShareQtCaptureSource::failure() const
{
  return mp_frames->failure();
}

bool ScreenShareQtCaptureSource::refused() const
{
  return mp_frames->refused();
}
