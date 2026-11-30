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

#ifndef MM_SYNTHETICAUDIOSINK_H
#define MM_SYNTHETICAUDIOSINK_H

#include "AudioClock.h"
#include "AudioPlaybackBackendInterface.h"
#include "ChirpMarkDetector.h"

#include <QList>
#include <QObject>

#include <memory>

#include <algorithm>
#include <vector>

class QTimer;
class SyntheticEchoPath;

/**
 * @class SyntheticAudioSink
 * @brief A speaker with no sound card: pulls at real-time pace and listens to what it would play for ChirpMarks, recording when each is heard.
 *
 * Like a device in pull mode it keeps a buffer of bufferMsecs filled ahead
 * of the clock: sample n (from start()) plays at the start plus n at
 * 48 kHz, and is pulled bufferMsecs before -- so the playback buffer counts
 * in the mouth-to-ear delay, as a real speaker's does.
 *
 * **Paced or pumped**, as SyntheticAudioSource.
 *
 * **A device's batch** (setPullFrames()): by default each chunk is its own
 * pull, the steady pace of a device that asks little and often. A sound
 * server on a large quantum asks for a whole batch at once instead; with
 * pull frames set, the sink asks for that many samples in one filler call,
 * as soon as the batch's first sample is due within bufferMsecs -- the
 * pattern a playout must survive, without any sound server.
 */
class SyntheticAudioSink : public QObject, public AudioPlaybackBackendInterface
{
  Q_OBJECT
public:
  SyntheticAudioSink( int chunk_msecs, int buffer_msecs, bool paced = true, AudioPreciseClock clock = monotonicMsecsPrecise,
                      QObject* parent = nullptr );

  [[nodiscard]] bool start( SamplesFiller filler ) override;
  void stop() override;
  [[nodiscard]] bool isActive() const noexcept override { return m_active; }
  [[nodiscard]] QString errorString() const override;

  /** @brief Asks for frames samples (48 kHz) in each pull, before start(); 0 (the default) pulls one chunk at a time. */
  void setPullFrames( int frames ) noexcept { m_pullFrames = std::max( 0, frames ); }

  /** @brief What it plays is told to path too, by the time it plays: a room the synthetic microphone hears it in. */
  void setEchoPath( std::shared_ptr<SyntheticEchoPath> path ) { mp_echoPath = std::move( path ); }

  /** @brief Pulls every sample due by the clock now, in chunks. */
  void pump();

  /** @brief When each mark was heard, on the clock, in fractional milliseconds. */
  [[nodiscard]] const QList<double>& markHearingMsecs() const noexcept { return m_hearings; }

  [[nodiscard]] int marksHeard() const noexcept { return static_cast<int>( m_hearings.size() ); }

  [[nodiscard]] const ChirpMarkDetector& detector() const noexcept { return m_detector; }

private:
  int m_chunkFrames;
  int m_bufferMsecs;
  int m_pullFrames = 0;
  std::shared_ptr<SyntheticEchoPath> mp_echoPath;
  AudioPreciseClock m_clock;
  QTimer* mp_timer = nullptr;
  SamplesFiller m_filler;
  bool m_active = false;
  double m_startMsecs = 0.0;
  qint64 m_pulledFrames = 0;
  std::vector<float> m_chunk;
  ChirpMarkDetector m_detector;
  QList<double> m_hearings;
};

#endif // MM_SYNTHETICAUDIOSINK_H
