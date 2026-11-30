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

#ifndef MM_AUDIOCAPTUREBACKENDINTERFACE_H
#define MM_AUDIOCAPTUREBACKENDINTERFACE_H

#include <QByteArray>
#include <QString>

#include <functional>
#include <span>

/**
 * @class AudioCaptureBackendInterface
 * @brief Where a pipeline's samples come from: a microphone, or a synthetic signal.
 *
 * Delivers the pipeline's format (AudioPipelineFormat: 48 kHz, mono,
 * float) whatever the device gives -- the conversion is the backend's --
 * in chunks of any length, on the thread the backend lives on.
 *
 * **Deliberately not a QObject**: the handler is a plain callable, so the
 * pipeline that consumes the samples need not be a QObject either, and a
 * test can drive a fake with no event loop at all.
 */
class AudioCaptureBackendInterface
{
public:
  /** @brief Receives each chunk of captured samples, in order, with no gap. */
  using SamplesHandler = std::function<void( std::span<const float> samples )>;

  virtual ~AudioCaptureBackendInterface() = default;

  /**
   * @brief Starts capturing, delivering every chunk to handler until stop().
   * @return False if the source cannot start; errorString() says why.
   */
  [[nodiscard]] virtual bool start( SamplesHandler handler ) = 0;

  /** @brief Stops capturing; no chunk is delivered after it returns. Harmless when not started. */
  virtual void stop() = 0;

  /** @brief True between a successful start() and stop(). */
  [[nodiscard]] virtual bool isActive() const noexcept = 0;

  /** @brief Why the last start() failed, or the source stopped by itself; empty otherwise. */
  [[nodiscard]] virtual QString errorString() const = 0;

  /** @brief What to ask of the device's stream from the next start() on, in milliseconds; a source without one ignores it. */
  virtual void setBufferMsecs( int ) {}

  /** @brief The id of the device the last start() opened (QAudioDevice::id()); empty for a source without one. */
  [[nodiscard]] virtual QByteArray deviceId() const { return QByteArray(); }

  /** @brief Told when the source stops by itself (a microphone unplugged), with why; called on the backend's thread, never inside a samples handler. */
  using StoppedHandler = std::function<void( const QString& reason )>;

  /**
   * @brief Asked at each start() for the id of the device to open (QAudioDevice::id()); empty: the system's default.
   *
   * **Asked again at every start**, a restart after a device stopped by
   * itself included: the person's chosen device unplugged, the chooser
   * names the default, never the device that just went.
   */
  using DeviceChooser = std::function<QByteArray()>;

  /** @brief Sets who is asked; a source without devices (a synthetic one) never asks. */
  virtual void setDeviceChooser( DeviceChooser chooser ) { m_deviceChooser = std::move( chooser ); }

  /** @brief Sets who is told; a source that never stops by itself (a synthetic one) never calls it. */
  virtual void setStoppedHandler( StoppedHandler handler ) { m_stoppedHandler = std::move( handler ); }

protected:
  /** @brief The chooser's answer now; empty with no chooser. */
  [[nodiscard]] QByteArray chosenDeviceId() const { return m_deviceChooser ? m_deviceChooser() : QByteArray(); }

  /** @brief Tells the stopped handler, if any. */
  void notifyStopped( const QString& reason ) const
  {
    if( m_stoppedHandler )
      m_stoppedHandler( reason );
  }

private:
  DeviceChooser m_deviceChooser;
  StoppedHandler m_stoppedHandler;
};

#endif // MM_AUDIOCAPTUREBACKENDINTERFACE_H
