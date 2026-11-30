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

#include "SyntheticAudioSource.h"
#include "AudioPipelineFormat.h"
#include "SyntheticEchoPath.h"

#include <QTimer>

#include <algorithm>
#include <cmath>

SyntheticAudioSource::SyntheticAudioSource( int chunk_msecs, int mark_interval_msecs, bool paced, AudioPreciseClock clock, QObject* parent )
 : QObject( parent ),
   m_chunkFrames( AudioPipelineFormat::framesFor( std::max( 1, chunk_msecs ) ) ),
   m_clock( std::move( clock ) ),
   m_signal( mark_interval_msecs )
{
  setObjectName( QStringLiteral( "SyntheticAudioSource" ) );
  if( paced )
  {
    mp_timer = new QTimer( this );
    mp_timer->setTimerType( Qt::PreciseTimer );
    mp_timer->setInterval( std::max( 1, chunk_msecs ) );
    connect( mp_timer, &QTimer::timeout, this, &SyntheticAudioSource::pump );
  }
}

bool SyntheticAudioSource::start( SamplesHandler handler )
{
  m_handler = std::move( handler );
  m_startMsecs = m_clock() - AudioPipelineFormat::msecsOf( m_signal.generatedFrames() );
  // The turns on the clock itself: on one machine two sources started apart still alternate.
  m_signal.setTurns( m_talkTurn, m_talkTurnMsecs, m_talkOverlapMsecs,
                     static_cast<qint64>( std::llround( m_startMsecs * AudioPipelineFormat::c_framesPerMsec ) ) );
  m_active = true;
  if( mp_timer )
    mp_timer->start();
  return true;
}

void SyntheticAudioSource::stop()
{
  if( mp_timer )
    mp_timer->stop();
  m_active = false;
  m_handler = nullptr;
  m_batch.clear(); // a batch not handed over is lost with the stream, as a device's
}

QString SyntheticAudioSource::errorString() const
{
  return QString();
}

void SyntheticAudioSource::pump()
{
  if( !m_active )
    return;
  const qint64 due = static_cast<qint64>( std::floor( ( m_clock() - m_startMsecs ) * AudioPipelineFormat::c_framesPerMsec ) );
  // Whole chunks only, as a device delivers them; with a batch, kept until the whole batch is there.
  const bool batch = m_deliveryFrames > 0;
  while( due - m_signal.generatedFrames() >= m_chunkFrames && m_active )
  {
    m_chunk.resize( static_cast<size_t>( m_chunkFrames ) );
    const qint64 first = m_signal.generatedFrames();
    m_signal.generate( m_chunk );
    if( mp_echoPath )
      mp_echoPath->addTo( m_startMsecs + AudioPipelineFormat::msecsOf( first ), m_chunk );
    if( !batch )
    {
      if( m_handler )
        m_handler( m_chunk );
      continue;
    }
    m_batch.insert( m_batch.end(), m_chunk.begin(), m_chunk.end() );
    if( static_cast<int>( m_batch.size() ) < m_deliveryFrames )
      continue;
    // Exactly the batch: what a chunk carried past it opens the next one.
    const std::vector<float> rest( m_batch.begin() + m_deliveryFrames, m_batch.end() );
    m_batch.resize( static_cast<size_t>( m_deliveryFrames ) );
    if( m_handler )
      m_handler( m_batch );
    m_batch = rest;
  }
}

QList<double> SyntheticAudioSource::markEmissionMsecs() const
{
  QList<double> emissions;
  for( qint64 frame : m_signal.markStartFrames() )
    emissions.append( m_startMsecs + AudioPipelineFormat::msecsOf( frame ) );
  return emissions;
}
