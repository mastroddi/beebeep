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

#include "QtMultimediaVoiceRecorderBackend.h"
#include "ChatMessageAttachment.h"
#include "VoiceRecorderObserverInterface.h"

#include "Log.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

namespace
{

/** Where the recorder's file lives while it records, and only then. */
QString recordingDirectory()
{
  return QStandardPaths::writableLocation( QStandardPaths::TempLocation ) + QLatin1String( "/beebeep-voice-notes" );
}

} // anonymous namespace

QtMultimediaVoiceRecorderBackend::QtMultimediaVoiceRecorderBackend( QObject* parent )
  : QObject( parent )
{
  m_captureSession.setAudioInput( &m_audioInput );
  m_captureSession.setRecorder( &m_recorder );
  m_platformAudioBitRate = m_recorder.audioBitRate();

  connect( &m_recorder, &QMediaRecorder::durationChanged, this, &QtMultimediaVoiceRecorderBackend::onDurationChanged );
  connect( &m_recorder, &QMediaRecorder::recorderStateChanged, this, &QtMultimediaVoiceRecorderBackend::onRecorderStateChanged );
  connect( &m_recorder, &QMediaRecorder::errorOccurred, this, &QtMultimediaVoiceRecorderBackend::onErrorOccurred );
  connect( &m_waveformExtractor, &VoiceWaveformExtractor::finished, this, &QtMultimediaVoiceRecorderBackend::onWaveformExtracted );
}

void QtMultimediaVoiceRecorderBackend::setObserver( VoiceRecorderObserverInterface* observer )
{
  mp_observer = observer;
}

bool QtMultimediaVoiceRecorderBackend::startRecording( int bitrate_bps, bool lowered )
{
  if( m_isRecording )
    return false;

  if( !m_recorder.isAvailable() )
    return false;

  const QString target_directory = recordingDirectory();
  QDir().mkpath( target_directory );

  const QMediaFormat format = resolveRecordingFormat();
  m_currentFilePath = target_directory + QLatin1Char( '/' ) + QStringLiteral( "voice-%1.%2" )
    .arg( QUuid::createUuid().toString( QUuid::WithoutBraces ), fileExtensionFor( format ) );

  m_recorder.setMediaFormat( format );
  // **The platform's own rate, except a note lowered for Bluetooth**: that one is asked of the platform's encoder, which honours it
  // as far as it can; any other goes back to the rate the recorder had when it was made.
  m_recorder.setAudioBitRate( lowered ? bitrate_bps : m_platformAudioBitRate );
  m_recorder.setOutputLocation( QUrl::fromLocalFile( m_currentFilePath ) );
  m_isRecording = true;
  m_recorder.record();

  return true;
}

void QtMultimediaVoiceRecorderBackend::stopRecording()
{
  m_recorder.stop();
}

Qt::PermissionStatus QtMultimediaVoiceRecorderBackend::microphonePermission() const
{
  return qApp->checkPermission( QMicrophonePermission() );
}

void QtMultimediaVoiceRecorderBackend::requestMicrophonePermission( QObject* context, std::function<void( bool granted )> on_result )
{
  qApp->requestPermission( QMicrophonePermission(), context, [ on_result = std::move( on_result ) ]( const QPermission& result )
  {
    on_result( result.status() == Qt::PermissionStatus::Granted );
  } );
}

void QtMultimediaVoiceRecorderBackend::onDurationChanged( qint64 duration_ms )
{
  if( m_isRecording && mp_observer != nullptr )
    mp_observer->onDurationChanged( duration_ms );
}

void QtMultimediaVoiceRecorderBackend::onRecorderStateChanged( QMediaRecorder::RecorderState state )
{
  // Only the Stopped transition that follows an actual in-progress
  // recording is ever reported -- the initial construction-time
  // StoppedState (every QMediaRecorder's own resting state before the
  // first record() call) must not be mistaken for "a recording just
  // finished." onErrorOccurred() already handles the failure case and
  // clears m_isRecording itself, so a Stopped transition reaching here
  // with m_isRecording still true always means a genuine, successful stop.
  if( state != QMediaRecorder::StoppedState || !m_isRecording )
    return;

  m_isRecording = false;
  m_finishedDurationMs = m_recorder.duration();
  m_waveformExtractor.extract( m_currentFilePath, ChatMessageAttachment::c_maxVoiceWaveformBars );
}

void QtMultimediaVoiceRecorderBackend::onWaveformExtracted( const QString& file_path, const QByteArray& waveform )
{
  if( file_path != m_currentFilePath )
  {
    QFile::remove( file_path ); // a newer recording already started -- this one's extraction was abandoned, and so is its file
    return;
  }

  // Read into memory and removed: the note is bytes from here on.
  QFile file( file_path );
  const QByteArray bytes = file.open( QIODevice::ReadOnly ) ? file.readAll() : QByteArray();
  file.close();
  QFile::remove( file_path );
  m_currentFilePath.clear();
  if( bytes.isEmpty() )
  {
    qCWarning( lcUi ) << "QtMultimediaVoiceRecorderBackend could not read the note it recorded";
    if( mp_observer != nullptr )
      mp_observer->onRecordingFailed( QStringLiteral( "the recording could not be read" ) );
    return;
  }
  if( mp_observer != nullptr )
    mp_observer->onRecordingFinished( bytes, m_finishedDurationMs, waveform );
}

void QtMultimediaVoiceRecorderBackend::onErrorOccurred( QMediaRecorder::Error error, const QString& error_string )
{
  Q_UNUSED( error )

  if( !m_isRecording )
    return;

  m_isRecording = false;
  if( !m_currentFilePath.isEmpty() )
    QFile::remove( m_currentFilePath ); // whatever the recorder had written
  m_currentFilePath.clear();

  if( mp_observer != nullptr )
    mp_observer->onRecordingFailed( error_string );
}

QMediaFormat QtMultimediaVoiceRecorderBackend::resolveRecordingFormat()
{
  QMediaFormat format;
  format.setFileFormat( QMediaFormat::Ogg );
  format.setAudioCodec( QMediaFormat::AudioCodec::Opus );

  if( format.isSupported( QMediaFormat::Encode ) )
    return format;

  QMediaFormat fallback;
  fallback.setFileFormat( QMediaFormat::Mpeg4Audio );
  fallback.setAudioCodec( QMediaFormat::AudioCodec::AAC );
  return fallback; // used even if still unsupported -- record() itself then fails via errorOccurred()
}

QString QtMultimediaVoiceRecorderBackend::fileExtensionFor( const QMediaFormat& format )
{
  switch( format.fileFormat() )
  {
  case QMediaFormat::Ogg:
    return QStringLiteral( "ogg" );
  case QMediaFormat::Mpeg4Audio:
    return QStringLiteral( "m4a" );
  default:
    return QStringLiteral( "dat" ); // unreachable in practice -- resolveRecordingFormat() only ever picks the two cases above
  }
}
