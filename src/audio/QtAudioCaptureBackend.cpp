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

#include "QtAudioCaptureBackend.h"
#include "AudioDeviceChoice.h"
#include "AudioLog.h"
#include "AudioPipelineFormat.h"
#include "AudioSampleConverter.h"

#include <QAudioSource>
#include <QMediaDevices>

#include <algorithm>

QtAudioCaptureBackend::QtAudioCaptureBackend( const QAudioDevice& device, int buffer_msecs, QObject* parent )
 : QObject( parent ),
   m_device( device ),
   m_bufferMsecs( buffer_msecs )
{
  setObjectName( QStringLiteral( "QtAudioCaptureBackend" ) );
}

QtAudioCaptureBackend::~QtAudioCaptureBackend()
{
  stop();
}

bool QtAudioCaptureBackend::start( SamplesHandler handler )
{
  stop();
  m_errorString.clear();
  // The chooser's device if it is connected now, else the one given at construction, else the system's default.
  QAudioDevice device = m_device;
  if( const QByteArray chosen_id = chosenDeviceId(); !chosen_id.isEmpty() )
    device = AudioDeviceChoice::deviceById( QAudioDevice::Input, chosen_id );
  if( device.isNull() )
    device = QMediaDevices::defaultAudioInput();
  m_openedId = device.id();
  if( device.isNull() )
  {
    m_errorString = QStringLiteral( "no audio input device" );
    qCWarning( lcAudio ) << qPrintable( objectName() ) << "cannot start:" << qPrintable( m_errorString );
    return false;
  }

  QAudioFormat wanted;
  wanted.setSampleRate( AudioPipelineFormat::c_sampleRate );
  wanted.setChannelCount( AudioPipelineFormat::c_channelCount );
  wanted.setSampleFormat( QAudioFormat::Float );
  m_format = device.isFormatSupported( wanted ) ? wanted : device.preferredFormat();

  mp_source = new QAudioSource( device, m_format, this );
  mp_source->setBufferSize( m_format.bytesForDuration( static_cast<qint64>( m_bufferMsecs ) * 1000 ) );
  mp_input = mp_source->start();
  if( !mp_input || mp_source->error() != QAudio::NoError )
  {
    m_errorString = QStringLiteral( "the audio input did not start (error %1)" ).arg( static_cast<int>( mp_source->error() ) );
    qCWarning( lcAudio ) << qPrintable( objectName() ) << "cannot start" << qPrintable( device.description() ) << ":" << qPrintable( m_errorString );
    stop();
    return false;
  }
  mp_resampler = std::make_unique<AudioResampler>( m_format.sampleRate(), AudioPipelineFormat::c_sampleRate );
  m_handler = std::move( handler );
  m_pendingBytes.clear();
  connect( mp_input, &QIODevice::readyRead, this, &QtAudioCaptureBackend::onReadyRead );
  connect( mp_source, &QAudioSource::stateChanged, this, &QtAudioCaptureBackend::onStateChanged );
  qCDebug( lcAudio ) << qPrintable( objectName() ) << "captures" << qPrintable( device.description() ) << "at"
                     << m_format.sampleRate() << "Hz," << m_format.channelCount() << "channel(s), format" << m_format.sampleFormat();
  return true;
}

void QtAudioCaptureBackend::stop()
{
  if( mp_source )
  {
    mp_source->stop();
    mp_source->deleteLater();
  }
  mp_source = nullptr;
  mp_input = nullptr;
  mp_resampler.reset();
  m_handler = nullptr;
}

bool QtAudioCaptureBackend::isActive() const noexcept
{
  return mp_source && mp_source->state() != QAudio::StoppedState;
}

void QtAudioCaptureBackend::onStateChanged( QAudio::State state )
{
  if( !mp_source || state != QAudio::StoppedState || mp_source->error() == QAudio::NoError )
    return;
  // Stopped by itself: a microphone unplugged, a device taken away.
  m_errorString = QStringLiteral( "the audio input stopped (error %1)" ).arg( static_cast<int>( mp_source->error() ) );
  qCWarning( lcAudio ) << qPrintable( objectName() ) << qPrintable( m_errorString );
  notifyStopped( m_errorString );
}

QString QtAudioCaptureBackend::errorString() const
{
  return m_errorString;
}

void QtAudioCaptureBackend::onReadyRead()
{
  if( !mp_input || !m_handler )
    return;
  // A read may end inside a frame: the rest of it comes with the next one.
  m_pendingBytes += mp_input->readAll();
  const qsizetype whole = m_pendingBytes.size() - m_pendingBytes.size() % std::max( 1, m_format.bytesPerFrame() );
  m_mono.clear();
  AudioSampleConverter::toMonoFloat( m_pendingBytes.constData(), whole, m_format, m_mono );
  m_pendingBytes.remove( 0, whole );
  m_resampled.clear();
  mp_resampler->process( m_mono, m_resampled );
  if( !m_resampled.empty() )
    m_handler( m_resampled );
}
