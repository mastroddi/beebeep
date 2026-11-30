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

#ifndef MM_QTAUDIOCAPTUREBACKEND_H
#define MM_QTAUDIOCAPTUREBACKEND_H

#include "AudioCaptureBackendInterface.h"
#include "AudioResampler.h"

#include <QAudioDevice>
#include <QAudio>
#include <QAudioFormat>
#include <QByteArray>
#include <QObject>

#include <memory>
#include <vector>

class QAudioSource;
class QIODevice;

/**
 * @class QtAudioCaptureBackend
 * @brief Captures a microphone through Qt Multimedia's QAudioSource, delivering the pipeline's format.
 *
 * Asks the device for 48 kHz mono float; a device that does not offer it
 * is opened in its preferred format, and its samples are mixed down to
 * mono and resampled here. Push mode: the source says when bytes are
 * ready, the handler gets them at once.
 *
 * Lives on the thread that creates it, which must run an event loop (a
 * call's media thread, the voice recorder's thread).
 */
class QtAudioCaptureBackend : public QObject, public AudioCaptureBackendInterface
{
  Q_OBJECT
public:
  /**
   * @param device The microphone; a null device means the system's default input.
   * @param buffer_msecs What is asked of the source's buffer: the capture's share of the delay.
   * @param parent The owner; null for a parentless backend, which must then be created on the thread it runs on.
   */
  QtAudioCaptureBackend( const QAudioDevice& device, int buffer_msecs, QObject* parent = nullptr );
  ~QtAudioCaptureBackend() override;

  [[nodiscard]] bool start( SamplesHandler handler ) override;
  void stop() override;
  [[nodiscard]] bool isActive() const noexcept override;
  [[nodiscard]] QString errorString() const override;
  void setBufferMsecs( int buffer_msecs ) override { m_bufferMsecs = buffer_msecs; }
  [[nodiscard]] QByteArray deviceId() const override { return m_openedId; }

  /** @brief The format the device was opened in; invalid before start(). */
  [[nodiscard]] const QAudioFormat& deviceFormat() const noexcept { return m_format; }

private slots:
  void onReadyRead();
  void onStateChanged( QAudio::State state );

private:
  QAudioDevice m_device;
  int m_bufferMsecs;
  QByteArray m_openedId; ///< The device the last start() opened
  QAudioFormat m_format;
  QAudioSource* mp_source = nullptr;
  QIODevice* mp_input = nullptr;
  std::unique_ptr<AudioResampler> mp_resampler;
  SamplesHandler m_handler;
  QByteArray m_pendingBytes;
  std::vector<float> m_mono;
  std::vector<float> m_resampled;
  QString m_errorString;
};

#endif // MM_QTAUDIOCAPTUREBACKEND_H
