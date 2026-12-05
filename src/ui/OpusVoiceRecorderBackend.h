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

#ifndef MM_OPUSVOICERECORDERBACKEND_H
#define MM_OPUSVOICERECORDERBACKEND_H

#include "OpusVoiceRecordingWorker.h"
#include "VoiceRecorderBackendInterface.h"

#include <QObject>
#include <QThread>

#include <memory>

/**
 * @class OpusVoiceRecorderBackend
 * @brief Records voice notes with BeeBEEP's own audio stack: the microphone through Qt Multimedia's QAudioSource, Opus at a fixed bit rate, an Ogg/Opus stream (RFC 7845) in memory, the waveform built while recording.
 *
 * **One format on every platform**, whatever Qt Multimedia's backend can
 * encode: `voice-<uuid>.ogg`, Opus in VoIP mode, mono, 48 kHz, 20 ms
 * frames, at the rate each recording is started with (`VoiceMessage/BitrateBps`,
 * 24 kbit/s by default, lower to a recipient over Bluetooth only) -- about
 * 3 KB a second, 360 KB for the longest note. No AAC fallback, no
 * platform's own encoder.
 *
 * **On a thread of its own** (OpusVoiceRecordingWorker): capture,
 * encoding and writing never wait for the GUI thread to finish drawing a
 * frame. This object is the GUI thread's face of it: the observer's
 * callbacks come from here, in order.
 *
 * The microphone permission is asked as Qt Multimedia's backend asked it
 * (QMicrophonePermission); the 120 s cap and the cancel stay VoiceRecorder's.
 */
class OpusVoiceRecorderBackend : public QObject, public VoiceRecorderBackendInterface
{
  Q_OBJECT
public:
  /** @brief Whether a microphone exists at all, asked before a recording starts. */
  using InputAvailability = std::function<bool()>;
  /** @brief Names the microphone a note records from, asked on this thread as each note starts. */
  using DeviceProvider = std::function<QAudioDevice()>;

  /**
   * @param capture_factory Makes the microphone on the recording thread; empty: the device provider's (else the system's default) through Qt Multimedia.
   * @param input_available Empty: Qt Multimedia's list of inputs is asked.
   * @param parent Owner; null for a parentless object.
   */
  explicit OpusVoiceRecorderBackend( OpusVoiceRecordingWorker::CaptureFactory capture_factory = {}, InputAvailability input_available = {}, QObject* parent = nullptr );
  ~OpusVoiceRecorderBackend() override;

  /** @brief Records each note from what provider names; the system's default while none is set. */
  void setDeviceProvider( DeviceProvider provider ) { m_deviceProvider = std::move( provider ); }

  void setObserver( VoiceRecorderObserverInterface* observer ) override;
  bool startRecording( int bitrate_bps, bool lowered ) override;
  void stopRecording() override;
  [[nodiscard]] Qt::PermissionStatus microphonePermission() const override;
  void requestMicrophonePermission( QObject* context, std::function<void( bool granted )> on_result ) override;

  /** @brief The microphone's level now, 0 to 1, updated every 100 ms while recording. */
  [[nodiscard]] float level() const noexcept { return m_level; }

  /** @brief The capture buffer asked of the microphone: the voice notes have no latency to win. */
  static constexpr int c_captureBufferMsecs = 100;

  /**
   * @brief The longest the end waits for the recording thread: past it the thread is left running (BoundedThreadStop).
   *
   * The backend lives as long as the process, so this is the quit's wait: a microphone stuck in its device must not hold it.
   */
  static constexpr int c_threadStopMsecs = 2000;

signals:
  void levelChanged( float level );

private slots:
  void onWorkerDurationChanged( qint64 duration_ms );
  void onWorkerLevelChanged( float level );
  void onWorkerFinished( const QByteArray& bytes, qint64 duration_ms, const QByteArray& waveform );
  void onWorkerFailed( const QString& reason );

private:
  std::unique_ptr<QThread> mp_thread; ///< released, never destroyed, if it outlives c_threadStopMsecs
  OpusVoiceRecordingWorker* mp_worker;
  InputAvailability m_inputAvailable;
  DeviceProvider m_deviceProvider;
  VoiceRecorderObserverInterface* mp_observer = nullptr;
  bool m_isRecording = false;
  float m_level = 0.0f;
};

#endif // MM_OPUSVOICERECORDERBACKEND_H
