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

#include "OpusVoiceRecorderBackend.h"
#include "BoundedThreadStop.h"
#include "ChatMessageAttachment.h"
#include "Log.h"
#include "MainThreadStage.h"
#include "QtAudioCaptureBackend.h"
#include "ThreadHandOff.h"
#include "ThreadsLeftRunning.h"
#include "VoiceRecorderObserverInterface.h"

#include <QCoreApplication>
#include <QMediaDevices>
#include <QPermissions>

OpusVoiceRecorderBackend::OpusVoiceRecorderBackend( OpusVoiceRecordingWorker::CaptureFactory capture_factory, InputAvailability input_available, QObject* parent )
 : QObject( parent ),
   mp_thread( std::make_unique<QThread>() ),
   m_inputAvailable( std::move( input_available ) )
{
  setObjectName( QStringLiteral( "OpusVoiceRecorderBackend" ) );
  if( !capture_factory )
  {
    capture_factory = []( const QAudioDevice& microphone ) -> std::unique_ptr<AudioCaptureBackendInterface> {
      return std::make_unique<QtAudioCaptureBackend>( microphone, c_captureBufferMsecs );
    };
  }
  if( !m_inputAvailable )
    m_inputAvailable = []() { return !QMediaDevices::audioInputs().isEmpty(); };

  OpusEncoderConfig config;
  // The bit rate is each start()'s: VoiceRecorder's choice for that note.
  config.frameMsecs = 20;
  // A file has no loss to protect against: the bits all go to the voice.
  config.inbandFec = false;
  config.expectedLossPercent = 0;
  // A note is a file sealed whole: its per-frame sizes never show on the wire, so the bits may go where the voice needs them.
  config.vbr = true;
  mp_worker = new OpusVoiceRecordingWorker( std::move( capture_factory ), config, ChatMessageAttachment::c_maxVoiceWaveformBars );
  mp_worker->moveToThread( mp_thread.get() );
  connect( mp_thread.get(), &QThread::finished, mp_worker, &QObject::deleteLater );
  connect( mp_worker, &OpusVoiceRecordingWorker::durationChanged, this, &OpusVoiceRecorderBackend::onWorkerDurationChanged );
  connect( mp_worker, &OpusVoiceRecordingWorker::levelChanged, this, &OpusVoiceRecorderBackend::onWorkerLevelChanged );
  connect( mp_worker, &OpusVoiceRecordingWorker::finished, this, &OpusVoiceRecorderBackend::onWorkerFinished );
  connect( mp_worker, &OpusVoiceRecordingWorker::failed, this, &OpusVoiceRecorderBackend::onWorkerFailed );
  mp_thread->setObjectName( QStringLiteral( "VoiceRecordingThread" ) );
  mp_thread->start();
}

OpusVoiceRecorderBackend::~OpusVoiceRecorderBackend()
{
  const MainThreadStage stage( "ending the voice recorder" );
  // The worker talks to this object by signals only: nothing of it is left to cut before the thread may be left running.
  if( BoundedThreadStop::stopWithin( mp_thread, c_threadStopMsecs, lcUi(), "OpusVoiceRecorderBackend" ) == BoundedThreadStop::Outcome::LeftRunning )
    ThreadsLeftRunning::note();
}

void OpusVoiceRecorderBackend::setObserver( VoiceRecorderObserverInterface* observer )
{
  mp_observer = observer;
}

bool OpusVoiceRecorderBackend::startRecording( int bitrate_bps, bool lowered )
{
  Q_UNUSED( lowered ) // our own encoder always takes the rate it is given
  if( m_isRecording || !m_inputAvailable() )
    return false;
  m_isRecording = true;
  // The person's microphone, resolved here: the settings are this thread's.
  const QAudioDevice microphone = m_deviceProvider ? m_deviceProvider() : QAudioDevice();
  OpusVoiceRecordingWorker* worker = mp_worker; // on the recording thread: posted, as every hand-off of ours
  QMetaObject::invokeMethod( mp_worker, ThreadHandOff::wrap( [ worker, bitrate_bps, microphone ]() { worker->start( bitrate_bps, microphone ); } ),
                             Qt::QueuedConnection );
  return true;
}

void OpusVoiceRecorderBackend::stopRecording()
{
  if( m_isRecording )
  {
    OpusVoiceRecordingWorker* worker = mp_worker;
    QMetaObject::invokeMethod( mp_worker, ThreadHandOff::wrap( [ worker ]() { worker->stop(); } ), Qt::QueuedConnection );
  }
}

Qt::PermissionStatus OpusVoiceRecorderBackend::microphonePermission() const
{
  return qApp->checkPermission( QMicrophonePermission() );
}

void OpusVoiceRecorderBackend::requestMicrophonePermission( QObject* context, std::function<void( bool granted )> on_result )
{
  qApp->requestPermission( QMicrophonePermission(), context, [on_result = std::move( on_result )]( const QPermission& result ) {
    on_result( result.status() == Qt::PermissionStatus::Granted );
  } );
}

void OpusVoiceRecorderBackend::onWorkerDurationChanged( qint64 duration_ms )
{
  if( m_isRecording && mp_observer )
    mp_observer->onDurationChanged( duration_ms );
}

void OpusVoiceRecorderBackend::onWorkerLevelChanged( float level )
{
  if( !m_isRecording )
    return;
  m_level = level;
  emit levelChanged( level );
}

void OpusVoiceRecorderBackend::onWorkerFinished( const QByteArray& bytes, qint64 duration_ms, const QByteArray& waveform )
{
  m_isRecording = false;
  m_level = 0.0f;
  emit levelChanged( m_level );
  if( mp_observer )
    mp_observer->onRecordingFinished( bytes, duration_ms, waveform );
}

void OpusVoiceRecorderBackend::onWorkerFailed( const QString& reason )
{
  m_isRecording = false;
  m_level = 0.0f;
  emit levelChanged( m_level );
  if( mp_observer )
    mp_observer->onRecordingFailed( reason );
}
