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


#include "ScreenShareViewController.h"
#include "ScreenShareDecodeWorker.h"


ScreenShareViewController::ScreenShareViewController( qint64 cache_bytes, bool threaded, QObject* parent )
  : QObject( parent )
  , mp_worker( new ScreenShareDecodeWorker( cache_bytes ) )
  , m_threaded( threaded )
{
  setObjectName( QStringLiteral( "ScreenShareViewController" ) );
  if( m_threaded )
  {
    m_thread.setObjectName( QStringLiteral( "ScreenShareDecode" ) );
    mp_worker->moveToThread( &m_thread );
    connect( &m_thread, &QThread::finished, mp_worker, &QObject::deleteLater );
    m_thread.start();
  }
  else
  {
    mp_worker->setParent( this );
  }
  // Queued across the thread, direct inline: the same connections either way.
  connect( this, &ScreenShareViewController::partSubmitted, mp_worker, &ScreenShareDecodeWorker::apply );
  connect( mp_worker, &ScreenShareDecodeWorker::frameDone, this, &ScreenShareViewController::onFrameDone );
  connect( mp_worker, &ScreenShareDecodeWorker::partFailed, this, &ScreenShareViewController::onPartFailed );
}

ScreenShareViewController::~ScreenShareViewController()
{
  if( m_threaded )
  {
    // The worker goes with the thread's end (deleteLater on finished): no part is applied after this.
    m_thread.quit();
    m_thread.wait();
  }
}

void ScreenShareViewController::submit( const ScreenShareFramePayload& part )
{
  emit partSubmitted( part );
}

void ScreenShareViewController::onFrameDone( quint32 frame_seq, bool ok, const QImage& picture, const QPoint& cursor, const QImage& cursor_shape,
                                             const QPoint& cursor_hot_spot, quint64 cache_hits, int cached_tiles, const QHash<int, quint64>& operations_applied )
{
  if( ok )
  {
    ++m_framesDecoded;
    m_picture = picture;
    m_cursor = cursor;
    m_cursorShape = cursor_shape;
    m_cursorHotSpot = cursor_hot_spot;
  }
  m_cacheHits = cache_hits;
  m_cachedTiles = cached_tiles;
  m_operationsApplied = operations_applied;
  emit frameDecoded( frame_seq, ok );
  if( ok )
    emit pictureChanged();
}

void ScreenShareViewController::onPartFailed( quint32 frame_seq, const QString& reason )
{
  Q_UNUSED( frame_seq )
  ++m_decodeFailures;
  m_lastFailure = reason;
}
