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

#include "SyntheticAudioSink.h"
#include "AudioPipelineFormat.h"
#include "SyntheticEchoPath.h"

#include <QTimer>

#include <algorithm>
#include <cmath>

SyntheticAudioSink::SyntheticAudioSink( int chunk_msecs, int buffer_msecs, bool paced, AudioPreciseClock clock, QObject* parent )
 : QObject( parent ),
   m_chunkFrames( AudioPipelineFormat::framesFor( std::max( 1, chunk_msecs ) ) ),
   m_bufferMsecs( std::max( 0, buffer_msecs ) ),
   m_clock( std::move( clock ) )
{
  setObjectName( QStringLiteral( "SyntheticAudioSink" ) );
  if( paced )
  {
    mp_timer = new QTimer( this );
    mp_timer->setTimerType( Qt::PreciseTimer );
    mp_timer->setInterval( std::max( 1, chunk_msecs ) );
    connect( mp_timer, &QTimer::timeout, this, &SyntheticAudioSink::pump );
  }
}

bool SyntheticAudioSink::start( SamplesFiller filler )
{
  m_filler = std::move( filler );
  m_startMsecs = m_clock() - AudioPipelineFormat::msecsOf( m_pulledFrames );
  m_active = true;
  pump();
  if( mp_timer )
    mp_timer->start();
  return true;
}

void SyntheticAudioSink::stop()
{
  if( mp_timer )
    mp_timer->stop();
  m_active = false;
  m_filler = nullptr;
}

QString SyntheticAudioSink::errorString() const
{
  return QString();
}

void SyntheticAudioSink::pump()
{
  if( !m_active )
    return;
  const double ahead = m_clock() - m_startMsecs + m_bufferMsecs;
  const qint64 due = static_cast<qint64>( std::floor( ahead * AudioPipelineFormat::c_framesPerMsec ) );
  // A chunk at a time is pulled once all of it is due; a batch as soon as its first sample is, as a device asks for a whole quantum.
  const bool batch = m_pullFrames > 0;
  const int pull_frames = batch ? m_pullFrames : m_chunkFrames;
  while( m_active && ( batch ? due > m_pulledFrames : due - m_pulledFrames >= m_chunkFrames ) )
  {
    m_chunk.assign( static_cast<size_t>( pull_frames ), 0.0f );
    if( m_filler )
      m_filler( m_chunk );
    if( mp_echoPath )
      mp_echoPath->played( m_startMsecs + AudioPipelineFormat::msecsOf( m_pulledFrames ), m_chunk );
    m_pulledFrames += pull_frames;
    // Sample n plays at the start plus n: the buffer is the time between its pull and then.
    for( qint64 frame : m_detector.feed( m_chunk ) )
      m_hearings.append( m_startMsecs + AudioPipelineFormat::msecsOf( frame ) );
  }
}
