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


#include "ScreenShareEncodeWorker.h"
#include "ScreenShareFramePayload.h"

#include <QCryptographicHash>
#include <QElapsedTimer>

#include <algorithm>
#include <cmath>

ScreenShareEncodeWorker::ScreenShareEncodeWorker( const ScreenShareConfig& config, quint64 seed, std::unique_ptr<ScreenShareSourceInterface> source, Clock clock, QObject* parent )
  : QObject( parent )
  , m_config( config )
  , mp_source( std::move( source ) )
  , m_clock( std::move( clock ) )
  , m_encoder( config, seed )
{
  m_monotonic.start();
}

ScreenShareEncodeWorker::~ScreenShareEncodeWorker()
{
  if( mp_source )
    mp_source->stop();
}

qint64 ScreenShareEncodeWorker::now() const
{
  return m_clock ? m_clock() : m_monotonic.elapsed();
}

QImage ScreenShareEncodeWorker::scaledToEdge( const QImage& frame, int max_edge )
{
  const int longest = std::max( frame.width(), frame.height() );
  if( longest <= 0 )
    return frame;
  QSize target = frame.size();
  if( longest > max_edge )
    target = target.scaled( max_edge, max_edge, Qt::KeepAspectRatio );
  // **Never past what a viewer shows**: the edge a setting allows may still hold more pixels than
  // ScreenShareFramePayload::isPlausibleSize() lets in (8192 x 4608), so two BeeBEEPs never stop each other.
  const qint64 pixels = qint64( target.width() ) * target.height();
  if( pixels > ScreenShareFramePayload::c_maxPicturePixels )
  {
    const double ratio = std::sqrt( static_cast<double>( ScreenShareFramePayload::c_maxPicturePixels ) / static_cast<double>( pixels ) );
    target = QSize( std::max( 1, static_cast<int>( target.width() * ratio ) ), std::max( 1, static_cast<int>( target.height() * ratio ) ) );
  }
  if( target == frame.size() )
    return frame;
  return frame.scaled( target, Qt::IgnoreAspectRatio, Qt::SmoothTransformation ).convertToFormat( QImage::Format_RGB32 );
}

void ScreenShareEncodeWorker::addViewer( const QUuid& viewer, quint32 codecs, quint32 cache_bytes )
{
  m_encoder.addViewer( viewer, codecs, cache_bytes );
}

void ScreenShareEncodeWorker::removeViewer( const QUuid& viewer )
{
  m_encoder.removeViewer( viewer );
}

void ScreenShareEncodeWorker::setOptimizeForVideo( bool on )
{
  m_encoder.setOptimizeForVideo( on );
}

void ScreenShareEncodeWorker::resetVideoDetection()
{
  m_encoder.resetVideoDetection();
}

void ScreenShareEncodeWorker::stopCapture()
{
  if( mp_source )
    mp_source->stop();
}

void ScreenShareEncodeWorker::captureIfDue( quint64 capture_tick )
{
  if( m_captured && capture_tick == m_capturedTick )
    return; // the same capture serves every request until the next tick
  m_captured = true;
  m_capturedTick = capture_tick;
  const qint64 now_msecs = now();
  const QImage captured = mp_source->newestFrame();
  if( captured.isNull() )
    return;
  const QImage frame = scaledToEdge( captured.format() == QImage::Format_RGB32 ? captured : captured.convertToFormat( QImage::Format_RGB32 ), m_config.maxEdgePixels );
  m_scale = captured.width() > 0 ? static_cast<double>( frame.width() ) / captured.width() : 1.0;
  m_encoder.setFrame( frame, now_msecs );
  if( m_encoder.damage().lastChangedTiles() > 0 || m_screenHash.isEmpty() )
  {
    QCryptographicHash hash( QCryptographicHash::Md5 );
    for( int y = 0; y < frame.height(); ++y )
      hash.addData( QByteArrayView( reinterpret_cast<const char*>( frame.constScanLine( y ) ), static_cast<qsizetype>( frame.width() ) * 4 ) );
    m_screenHash = QString::fromLatin1( hash.result().toHex() );
  }
  QPoint hot_spot;
  const QImage shape = mp_source->cursorShape( &hot_spot );
  const QPoint position = mp_source->cursorPosition();
  const QPoint scaled = position.x() < 0 || position.y() < 0 ? QPoint( -1, -1 ) : QPoint( static_cast<int>( position.x() * m_scale ), static_cast<int>( position.y() * m_scale ) );
  m_encoder.setCursor( scaled, shape, hot_spot, mp_source->cursorShapeSerial() );
}

void ScreenShareEncodeWorker::encode( const QUuid& viewer, bool keyframe, quint64 capture_tick )
{
  QElapsedTimer spent;
  spent.start();
  ScreenShareEncodedFrame frame;
  frame.viewer = viewer;
  if( !mp_source || m_failed )
  {
    emit frameEncoded( frame, m_encoder.stats(), m_screenHash, 0 );
    return;
  }
  const QString failure = mp_source->failure();
  if( !failure.isEmpty() )
  {
    m_failed = true;
    emit captureFailed( failure, mp_source->refused() );
    emit frameEncoded( frame, m_encoder.stats(), m_screenHash, 0 );
    return;
  }
  captureIfDue( capture_tick );
  frame = m_encoder.encodeFor( viewer, keyframe, now() );
  emit frameEncoded( frame, m_encoder.stats(), m_screenHash, static_cast<int>( spent.elapsed() ) );
}
