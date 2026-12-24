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
#include "AudioOutputFormat.h"
#include "Log.h"
#ifdef Q_OS_WIN
  #include "WindowsSpeakerVolume.h"
#endif

#include <QAudioFormat>
#include <QAudioSink>
#include <QBuffer>
#include <QCoreApplication>
#include <QDebug>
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

/** Appends value (-1..1) as one sample in format's sample format, once per channel: native byte order, as QAudioSink reads it. */
void appendSample( QByteArray& pcm, const QAudioFormat& format, double value )
{
  for( int channel = 0; channel < format.channelCount(); ++channel )
  {
    switch( format.sampleFormat() )
    {
    case QAudioFormat::UInt8:
    {
      const quint8 sample = static_cast<quint8>( std::lround( 128.0 + value * 127.0 ) );
      pcm.append( reinterpret_cast<const char*>( &sample ), sizeof( sample ) );
      break;
    }
    case QAudioFormat::Int32:
    {
      const qint32 sample = static_cast<qint32>( std::lround( value * 2147483647.0 ) );
      pcm.append( reinterpret_cast<const char*>( &sample ), sizeof( sample ) );
      break;
    }
    case QAudioFormat::Float:
    {
      const float sample = static_cast<float>( value );
      pcm.append( reinterpret_cast<const char*>( &sample ), sizeof( sample ) );
      break;
    }
    default:
    {
      const qint16 sample = static_cast<qint16>( std::lround( value * 32767.0 ) );
      pcm.append( reinterpret_cast<const char*>( &sample ), sizeof( sample ) );
      break;
    }
    }
  }
}

void appendBurst( QByteArray& pcm, const QAudioFormat& format, double seconds )
{
  const int rate = format.sampleRate();
  const int samples = static_cast<int>( seconds * rate );
  const int edge = static_cast<int>( c_edgeSecs * rate );
  for( int i = 0; i < samples; ++i )
  {
    const double t = static_cast<double>( i ) / rate;
    const double envelope = std::min( { 1.0, static_cast<double>( i ) / edge, static_cast<double>( samples - i ) / edge } );
    appendSample( pcm, format, c_amplitude * envelope * ( std::sin( 2.0 * std::numbers::pi * c_lowHz * t ) + std::sin( 2.0 * std::numbers::pi * c_highHz * t ) ) );
  }
}

void appendSilence( QByteArray& pcm, const QAudioFormat& format, double seconds )
{
  const int samples = static_cast<int>( seconds * format.sampleRate() );
  for( int i = 0; i < samples; ++i )
    appendSample( pcm, format, 0.0 );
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

QAudioFormat RingTone::wantedFormat()
{
  QAudioFormat format;
  format.setSampleRate( c_sampleRate );
  format.setChannelCount( 1 );
  format.setSampleFormat( QAudioFormat::Int16 );
  return format;
}

QAudioFormat RingTone::formatFor( const QAudioDevice& device )
{
  return AudioOutputFormat::forDevice( device, c_sampleRate, QAudioFormat::Int16 );
}

QByteArray RingTone::cycle( const QAudioFormat& format )
{
  QByteArray pcm;
  if( !format.isValid() )
    return pcm;
  appendBurst( pcm, format, c_burstSecs );
  appendSilence( pcm, format, c_gapSecs );
  appendBurst( pcm, format, c_burstSecs );
  appendSilence( pcm, format, c_pauseSecs );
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
  // **A new sink at each start**: one kept from an earlier start may hold a speaker that went and came back since, and says nothing of it.
  letSinkGo();
  if( device.isNull() )
  {
    if( !m_unavailableReported )
      qCWarning( lcUi ) << qPrintable( objectName() ) << "has no audio output: the ring is silent, the banner shows";
    m_unavailableReported = true;
    m_playingOnce = false;
    return;
  }
  // The device's own format when it refuses ours: a sink on a format it cannot take plays nothing.
  const QAudioFormat format = formatFor( device );
  m_cycle = cycle( format );
  mp_sink = new QAudioSink( device, format, this );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "plays on" << qPrintable( device.description() ) << "at" << format.sampleRate()
                  << "Hz," << format.channelCount() << "channel(s), format" << format.sampleFormat();
  m_sinkDeviceId = device.id();
  if( mp_buffer == nullptr )
    mp_buffer = new QBuffer( &m_cycle, this );
  connect( mp_sink, &QAudioSink::stateChanged, this, &RingTone::onSinkStateChanged );
  if( m_playingOnce )
  {
    qCInfo( lcUi ) << qPrintable( objectName() ) << "tests the speaker, before:" << qPrintable( testFacts() );
    // Windows keeps a program's volume, mute and chosen output by its file: another copy elsewhere has its own.
    qCInfo( lcUi ) << qPrintable( objectName() ) << "belongs to the program" << QCoreApplication::applicationFilePath();
  }
  playCycle();
}

void RingTone::onSinkStateChanged()
{
  if( m_playingOnce )
    qCInfo( lcUi ) << qPrintable( objectName() ) << "tests the speaker:" << qPrintable( testFacts() );
  if( mp_sink->error() != QAudio::NoError && mp_sink->state() != QAudio::IdleState ) // Idle's "underrun" is the cycle's end
    qCWarning( lcUi ) << qPrintable( objectName() ) << "the sound stopped, error" << mp_sink->error();
  if( mp_sink->state() != QAudio::IdleState )
    return;

  m_playingOnce = false; // a test's one cycle played
  // The cycle played: again, while it rings -- queued, out of the sink's own signal, since playCycle() stops it.
  if( m_ringing )
    QMetaObject::invokeMethod( this, [ this ]() { if( m_ringing && mp_sink != nullptr ) playCycle(); }, Qt::QueuedConnection );
}

void RingTone::letSinkGo()
{
  if( mp_sink == nullptr )
    return;
  mp_sink->disconnect( this );
  mp_sink->stop();
  delete mp_sink;
  mp_sink = nullptr;
  mp_buffer->close(); // its place is the old sink's: a test would tell it as its own
}

QString RingTone::testFacts() const
{
  QString facts;
  QDebug( &facts ).nospace() << mp_sink->state() << ", " << mp_sink->error() << ", " << mp_buffer->pos() << " of " << m_cycle.size() << " bytes read, "
                             << mp_sink->processedUSecs() / 1000 << " ms played";
#ifdef Q_OS_WIN
  facts += QStringLiteral( "; volume: " ) + WindowsSpeakerVolume::describe( m_sinkDeviceId );
#endif
  return facts;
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
  if( mp_sink->error() != QAudio::NoError )
    qCWarning( lcUi ) << qPrintable( objectName() ) << "could not start the sound, error" << mp_sink->error();
}

void RingTone::stopSound()
{
  if( mp_sink != nullptr )
    mp_sink->stop();
}
