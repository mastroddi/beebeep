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

#include "QtAudioPlaybackBackend.h"
#include "AudioDeviceChoice.h"
#include "AudioLog.h"
#include "AudioOutputFormat.h"
#include "AudioPipelineFormat.h"
#include "AudioPullDevice.h"

#include <QAudioSink>
#include <QMediaDevices>

QtAudioPlaybackBackend::QtAudioPlaybackBackend( const QAudioDevice& device, int buffer_msecs, QObject* parent )
 : QObject( parent ),
   m_device( device ),
   m_bufferMsecs( buffer_msecs )
{
  setObjectName( QStringLiteral( "QtAudioPlaybackBackend" ) );
}

QtAudioPlaybackBackend::~QtAudioPlaybackBackend()
{
  stop();
}

bool QtAudioPlaybackBackend::start( SamplesFiller filler )
{
  stop();
  m_errorString.clear();
  // The chooser's device if it is connected now, else the one given at construction, else the system's default.
  QAudioDevice device = m_device;
  if( const QByteArray chosen_id = chosenDeviceId(); !chosen_id.isEmpty() )
    device = AudioDeviceChoice::deviceById( QAudioDevice::Output, chosen_id );
  if( device.isNull() )
    device = QMediaDevices::defaultAudioOutput();
  m_openedId = device.id();
  if( device.isNull() )
  {
    m_errorString = QStringLiteral( "no audio output device" );
    qCWarning( lcAudio ) << qPrintable( objectName() ) << "cannot start:" << qPrintable( m_errorString );
    return false;
  }

  // The voice stays mono up to the speaker, the echo canceller's reference included: AudioPullDevice writes each sample to
  // every channel of the speaker's own count.
  m_format = AudioOutputFormat::forDevice( device, AudioPipelineFormat::c_sampleRate, QAudioFormat::Float );

  mp_pullDevice = new AudioPullDevice( m_format, std::move( filler ), this );
  mp_pullDevice->open( QIODevice::ReadOnly );
  mp_sink = new QAudioSink( device, m_format, this );
  mp_sink->setBufferSize( m_format.bytesForDuration( static_cast<qint64>( m_bufferMsecs ) * 1000 ) );
  connect( mp_sink, &QAudioSink::stateChanged, this, &QtAudioPlaybackBackend::onStateChanged );
  mp_sink->start( mp_pullDevice );
  if( mp_sink->error() != QAudio::NoError )
  {
    m_errorString = QStringLiteral( "the audio output did not start (error %1)" ).arg( static_cast<int>( mp_sink->error() ) );
    qCWarning( lcAudio ) << qPrintable( objectName() ) << "cannot start" << qPrintable( device.description() ) << ":" << qPrintable( m_errorString );
    stop();
    return false;
  }
  qCDebug( lcAudio ) << qPrintable( objectName() ) << "plays to" << qPrintable( device.description() ) << "at"
                     << m_format.sampleRate() << "Hz," << m_format.channelCount() << "channel(s), format" << m_format.sampleFormat();
  return true;
}

void QtAudioPlaybackBackend::stop()
{
  if( mp_sink )
  {
    mp_sink->stop();
    mp_sink->deleteLater();
  }
  if( mp_pullDevice )
  {
    mp_pullDevice->close();
    mp_pullDevice->deleteLater();
  }
  mp_sink = nullptr;
  mp_pullDevice = nullptr;
}

bool QtAudioPlaybackBackend::isActive() const noexcept
{
  return mp_sink && mp_sink->state() != QAudio::StoppedState;
}

void QtAudioPlaybackBackend::onStateChanged( QAudio::State state )
{
  if( !mp_sink || state != QAudio::StoppedState || mp_sink->error() == QAudio::NoError )
    return;
  // Stopped by itself: headphones unplugged, a device taken away.
  m_errorString = QStringLiteral( "the audio output stopped (error %1)" ).arg( static_cast<int>( mp_sink->error() ) );
  qCWarning( lcAudio ) << qPrintable( objectName() ) << qPrintable( m_errorString );
  notifyStopped( m_errorString );
}

QString QtAudioPlaybackBackend::errorString() const
{
  return m_errorString;
}
