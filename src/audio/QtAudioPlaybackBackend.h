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

#ifndef MM_QTAUDIOPLAYBACKBACKEND_H
#define MM_QTAUDIOPLAYBACKBACKEND_H

#include "AudioPlaybackBackendInterface.h"

#include <QAudio>
#include <QAudioDevice>
#include <QAudioFormat>
#include <QObject>

class AudioPullDevice;
class QAudioSink;

/**
 * @class QtAudioPlaybackBackend
 * @brief Plays to a speaker through Qt Multimedia's QAudioSink in pull mode, on an AudioPullDevice.
 *
 * Asks the device for 48 kHz mono float, else opens it in its preferred
 * format and converts at the pull device. The sink's own clock decides when
 * samples are needed.
 *
 * Lives on the thread that creates it, which must run an event loop.
 */
class QtAudioPlaybackBackend : public QObject, public AudioPlaybackBackendInterface
{
  Q_OBJECT
public:
  /**
   * @param device The speaker; a null device means the system's default output.
   * @param buffer_msecs What is asked of the sink's buffer: the playback's share of the delay.
   * @param parent The owner; null for a parentless backend, which must then be created on the thread it runs on.
   */
  QtAudioPlaybackBackend( const QAudioDevice& device, int buffer_msecs, QObject* parent = nullptr );
  ~QtAudioPlaybackBackend() override;

  [[nodiscard]] bool start( SamplesFiller filler ) override;
  void stop() override;
  [[nodiscard]] bool isActive() const noexcept override;
  [[nodiscard]] QString errorString() const override;
  void setBufferMsecs( int buffer_msecs ) override { m_bufferMsecs = buffer_msecs; }
  [[nodiscard]] QByteArray deviceId() const override { return m_openedId; }

  /** @brief The format the device was opened in; invalid before start(). */
  [[nodiscard]] const QAudioFormat& deviceFormat() const noexcept { return m_format; }

private slots:
  void onStateChanged( QAudio::State state );

private:
  QAudioDevice m_device;
  int m_bufferMsecs;
  QByteArray m_openedId; ///< The device the last start() opened
  QAudioFormat m_format;
  QAudioSink* mp_sink = nullptr;
  AudioPullDevice* mp_pullDevice = nullptr;
  QString m_errorString;
};

#endif // MM_QTAUDIOPLAYBACKBACKEND_H
