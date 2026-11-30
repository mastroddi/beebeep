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

#ifndef MM_AUDIOPULLDEVICE_H
#define MM_AUDIOPULLDEVICE_H

#include "AudioPlaybackBackendInterface.h"
#include "AudioResampler.h"

#include <QAudioFormat>
#include <QIODevice>

#include <vector>

/**
 * @class AudioPullDevice
 * @brief The QIODevice a QAudioSink reads in pull mode: each read asks the pipeline's filler for samples and returns them in the device's format.
 *
 * The filler always works at 48 kHz mono; a device at another rate gets
 * them resampled, the few samples a read leaves over kept for the next.
 * Never runs short: a read returns all it was asked for. **One read, one
 * filler call** (but for a resampler's rounding): the filler sees each of the
 * device's pulls whole, its size and its pace.
 *
 * **Deliberately unbuffered** (open() adds QIODevice::Unbuffered): QIODevice's
 * own read buffer would answer a small read by asking readData() for 16 KB
 * -- 85 ms of float samples played late, and a pull the filler never sees
 * as it was.
 */
class AudioPullDevice : public QIODevice
{
  Q_OBJECT
public:
  AudioPullDevice( const QAudioFormat& format, AudioPlaybackBackendInterface::SamplesFiller filler, QObject* parent = nullptr );

  /** @brief Opens in mode, always unbuffered. */
  bool open( OpenMode mode ) override;
  [[nodiscard]] bool isSequential() const override;
  [[nodiscard]] qint64 bytesAvailable() const override;

protected:
  qint64 readData( char* data, qint64 max_size ) override;
  qint64 writeData( const char* data, qint64 max_size ) override;

private:
  QAudioFormat m_format;
  AudioPlaybackBackendInterface::SamplesFiller m_filler;
  AudioResampler m_resampler;
  std::vector<float> m_pipelineSamples;
  std::vector<float> m_deviceSamples;
};

#endif // MM_AUDIOPULLDEVICE_H
