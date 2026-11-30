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


#include "RingTone.h"
#include "Log.h"

#include <QAudioFormat>
#include <QAudioSink>
#include <QBuffer>
#include <QMediaDevices>

#include <cmath>
#include <numbers>

namespace
{
constexpr double c_lowHz = 440.0;
constexpr double c_highHz = 480.0;
constexpr double c_burstSecs = 0.4;
constexpr double c_gapSecs = 0.2;
constexpr double c_pauseSecs = 2.0;
constexpr double c_amplitude = 0.25;    ///< Of full scale, each tone: together they never clip
constexpr double c_edgeSecs = 0.01;     ///< A burst fades in and out this long: no click

void appendBurst( QByteArray& pcm, double seconds )
{
  const int samples = static_cast<int>( seconds * RingTone::c_sampleRate );
  const int edge = static_cast<int>( c_edgeSecs * RingTone::c_sampleRate );
  for( int i = 0; i < samples; ++i )
  {
    const double t = static_cast<double>( i ) / RingTone::c_sampleRate;
    const double envelope = std::min( { 1.0, static_cast<double>( i ) / edge, static_cast<double>( samples - i ) / edge } );
    const double value = c_amplitude * envelope * ( std::sin( 2.0 * std::numbers::pi * c_lowHz * t ) + std::sin( 2.0 * std::numbers::pi * c_highHz * t ) );
    const qint16 sample = static_cast<qint16>( std::lround( value * 32767.0 ) );
    pcm.append( reinterpret_cast<const char*>( &sample ), sizeof( sample ) ); // little-endian on every target BeeBEEP builds for
  }
}

void appendSilence( QByteArray& pcm, double seconds )
{
  pcm.append( QByteArray( static_cast<qsizetype>( seconds * RingTone::c_sampleRate ) * 2, '\0' ) );
}
}

RingTone::RingTone( QObject* parent )
 : QObject( parent )
{
  setObjectName( QStringLiteral( "RingTone" ) );
}

RingTone::~RingTone()
{
  if( mp_sink != nullptr )
    mp_sink->stop();
}

QByteArray RingTone::cycle()
{
  QByteArray pcm;
  appendBurst( pcm, c_burstSecs );
  appendSilence( pcm, c_gapSecs );
  appendBurst( pcm, c_burstSecs );
  appendSilence( pcm, c_pauseSecs );
  return pcm;
}

void RingTone::start()
{
  if( m_ringing )
    return;
  m_ringing = true;
  m_playingOnce = false;
  startSound();
}

void RingTone::playOnce()
{
  if( m_ringing )
    return;
  m_playingOnce = true;
  startSound();
}

void RingTone::stop()
{
  if( !m_ringing )
    return;
  m_ringing = false;
  stopSound();
}

void RingTone::startSound()
{
  const QAudioDevice device = m_deviceProvider ? m_deviceProvider() : QMediaDevices::defaultAudioOutput();
  if( mp_sink != nullptr && device.id() != m_sinkDeviceId )
  {
    // Another speaker since the last ring: a new sink on it, the old one let go.
    mp_sink->stop();
    delete mp_sink;
    mp_sink = nullptr;
  }
  if( mp_sink == nullptr )
  {
    if( device.isNull() )
    {
      if( !m_unavailableReported )
        qCWarning( lcUi ) << qPrintable( objectName() ) << "has no audio output: the ring is silent, the banner shows";
      m_unavailableReported = true;
      return;
    }
    QAudioFormat format;
    format.setSampleRate( c_sampleRate );
    format.setChannelCount( 1 );
    format.setSampleFormat( QAudioFormat::Int16 );
    m_cycle = cycle();
    mp_sink = new QAudioSink( device, format, this );
    m_sinkDeviceId = device.id();
    if( mp_buffer == nullptr )
      mp_buffer = new QBuffer( &m_cycle, this );
    // The cycle played: again, while it rings -- queued, out of the sink's own signal, since playCycle() stops it.
    connect( mp_sink, &QAudioSink::stateChanged, this, [ this ]( QAudio::State state )
    {
      if( state == QAudio::IdleState && m_ringing )
        QMetaObject::invokeMethod( this, [ this ]() { if( m_ringing ) playCycle(); }, Qt::QueuedConnection );
      else if( state == QAudio::IdleState )
        m_playingOnce = false; // a test's one cycle played
    } );
  }
  playCycle();
}

void RingTone::playCycle()
{
  // **Stopped first**: a sink Idle at the cycle's end is still started, and start() on it is refused ("called while
  // already started"); stopped, it starts again from the rewound buffer.
  if( mp_sink->state() != QAudio::StoppedState )
    mp_sink->stop();
  mp_buffer->close();
  mp_buffer->open( QIODevice::ReadOnly );
  mp_sink->start( mp_buffer );
}

void RingTone::stopSound()
{
  if( mp_sink != nullptr )
    mp_sink->stop();
}
