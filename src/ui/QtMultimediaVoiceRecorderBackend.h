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

#ifndef MM_QTMULTIMEDIAVOICERECORDERBACKEND_H
#define MM_QTMULTIMEDIAVOICERECORDERBACKEND_H

#include "VoiceRecorderBackendInterface.h"
#include "VoiceWaveformExtractor.h"

#include <QAudioInput>
#include <QMediaCaptureSession>
#include <QMediaFormat>
#include <QMediaRecorder>
#include <QObject>

/**
 * @class QtMultimediaVoiceRecorderBackend
 * @brief The real VoiceRecorderBackendInterface adapter, over Qt Multimedia's QMediaCaptureSession/QAudioInput/QMediaRecorder trio.
 *
 * Owns all three Qt objects directly (a QAudioInput with no explicit
 * QAudioDevice always means "the platform's current default input
 * device," exactly what a voice-note recorder needs -- no device picker in
 * this project's scope). Resolves its own recording format at
 * startRecording() time: Opus in an Ogg container (matches WhatsApp's own
 * choice, tiny at voice-note bitrates), falling back to AAC in an M4A
 * container only if the current platform's Qt Multimedia backend can't
 * encode Opus/Ogg -- not expected to trigger on desktop (the FFmpeg
 * backend covers both), kept as a real fallback for whatever a mobile
 * platform's own native backend actually supports.
 *
 * **Reports a stop only once the waveform is computed**: the finished file
 * goes through an owned VoiceWaveformExtractor first, so
 * onRecordingFinished() hands VoiceRecorder the bytes, duration and
 * waveform together -- the compose preview and the send never see a note
 * without the shape it will be offered with.
 *
 * **Deliberately a file while it records, and only then**:
 * QMediaRecorder::setOutputDevice() works on the FFmpeg backend alone, not
 * on iOS's Darwin one, so the recorder writes into a private temporary
 * folder; at the stop the file is read into memory and removed, and a
 * failure removes it too. Nothing after the recorder ever sees a path.
 */
class QtMultimediaVoiceRecorderBackend : public QObject, public VoiceRecorderBackendInterface
{
  Q_OBJECT

public:
  explicit QtMultimediaVoiceRecorderBackend( QObject* parent = nullptr );

  void setObserver( VoiceRecorderObserverInterface* observer ) override;
  bool startRecording( int bitrate_bps, bool lowered ) override;
  void stopRecording() override;
  [[nodiscard]] Qt::PermissionStatus microphonePermission() const override;
  void requestMicrophonePermission( QObject* context, std::function<void( bool granted )> on_result ) override;

private slots:
  void onDurationChanged( qint64 duration_ms );
  void onRecorderStateChanged( QMediaRecorder::RecorderState state );
  void onErrorOccurred( QMediaRecorder::Error error, const QString& error_string );
  void onWaveformExtracted( const QString& file_path, const QByteArray& waveform );

private:
  /** @brief Opus/Ogg if this platform's backend can encode it, AAC/M4A otherwise -- see this class's own comment. */
  [[nodiscard]] static QMediaFormat resolveRecordingFormat();

  /** @brief The extension matching resolveRecordingFormat()'s own choice -- only ever "ogg" or "m4a" in practice, since those are the only two file formats this method ever picks. */
  [[nodiscard]] static QString fileExtensionFor( const QMediaFormat& format );

  QMediaCaptureSession m_captureSession;
  QAudioInput m_audioInput;
  QMediaRecorder m_recorder;
  int m_platformAudioBitRate = 0; ///< The recorder's rate as made: what a note not lowered for Bluetooth is recorded at.
  VoiceWaveformExtractor m_waveformExtractor;
  VoiceRecorderObserverInterface* mp_observer = nullptr;
  QString m_currentFilePath;
  qint64 m_finishedDurationMs = 0;
  bool m_isRecording = false;

};

#endif // MM_QTMULTIMEDIAVOICERECORDERBACKEND_H
