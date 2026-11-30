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

#include "ScreenShareCaptureFrames.h"

#include <QMutexLocker>

void ScreenShareCaptureFrames::setFrame( const QVideoFrame& frame )
{
  const QMutexLocker locker( &m_mutex );
  m_frame = frame;
  ++m_serial;
}

QVideoFrame ScreenShareCaptureFrames::newestFrame( quint64* serial ) const
{
  const QMutexLocker locker( &m_mutex );
  if( serial != nullptr )
    *serial = m_serial;
  return m_frame;
}

void ScreenShareCaptureFrames::setCursor( const QPoint& cursor )
{
  const QMutexLocker locker( &m_mutex );
  m_cursor = cursor;
}

QPoint ScreenShareCaptureFrames::cursor() const
{
  const QMutexLocker locker( &m_mutex );
  return m_cursor;
}

void ScreenShareCaptureFrames::setTitle( const QString& title )
{
  const QMutexLocker locker( &m_mutex );
  m_title = title;
}

QString ScreenShareCaptureFrames::title() const
{
  const QMutexLocker locker( &m_mutex );
  return m_title;
}

void ScreenShareCaptureFrames::setFailure( const QString& failure, bool refused )
{
  const QMutexLocker locker( &m_mutex );
  if( !m_failure.isEmpty() )
    return;
  m_failure = failure.isEmpty() ? QStringLiteral( "the screen capture failed" ) : failure;
  m_refused = refused;
}

QString ScreenShareCaptureFrames::failure() const
{
  const QMutexLocker locker( &m_mutex );
  return m_failure;
}

bool ScreenShareCaptureFrames::refused() const
{
  const QMutexLocker locker( &m_mutex );
  return m_refused;
}
