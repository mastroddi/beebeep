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

#ifndef MM_SYNTHETICAUDIOSOURCE_H
#define MM_SYNTHETICAUDIOSOURCE_H

#include "AudioCaptureBackendInterface.h"
#include "AudioClock.h"
#include "SyntheticVoiceSignal.h"

#include <QList>
#include <QObject>

#include <algorithm>
#include <memory>
#include <vector>

class QTimer;
class SyntheticEchoPath;

/**
 * @class SyntheticAudioSource
 * @brief A microphone with no sound card: SyntheticVoiceSignal delivered at real-time pace, each mark's emission time recorded.
 *
 * Every chunk period (10 ms) it delivers the samples the monotonic clock
 * says are due since start(), as a device would after capturing them. A
 * mark's emission time is when its first sample was "spoken": the start
 * plus its index at 48 kHz -- so the capture's own buffering counts in the
 * mouth-to-ear delay, as a real microphone's does.
 *
 * **Paced or pumped**: paced, its own timer delivers; pumped, it never
 * starts a timer and the caller calls pump() with a clock of its own --
 * a test running minutes of audio in milliseconds.
 *
 * **A device's batch** (setDeliveryFrames()), the mirror of the synthetic
 * speaker's: by default each chunk is its own delivery. A sound server on
 * a large quantum hands over a whole batch at once instead; with delivery
 * frames set, the source keeps its chunks until that many samples are
 * due, then delivers them in one handler call -- each sample still
 * "spoken", and heard by the room, at its own time.
 */
class SyntheticAudioSource : public QObject, public AudioCaptureBackendInterface
{
  Q_OBJECT
public:
  /**
   * @param chunk_msecs How often a paced source delivers, and the size of its chunks.
   * @param mark_interval_msecs How far apart the marks (the timing beeps the mouth-to-ear delay is measured on) are spoken.
   * @param paced False: no timer, pump() drives it.
   * @param clock Fractional milliseconds, monotonic; a pumped source takes the test's own.
   * @param parent The owner; null for a parentless source.
   */
  SyntheticAudioSource( int chunk_msecs, int mark_interval_msecs, bool paced = true, AudioPreciseClock clock = monotonicMsecsPrecise,
                        QObject* parent = nullptr );

  [[nodiscard]] bool start( SamplesHandler handler ) override;
  void stop() override;
  [[nodiscard]] bool isActive() const noexcept override { return m_active; }
  [[nodiscard]] QString errorString() const override;

  /** @brief Delivers every sample due by the clock now, in chunks. */
  void pump();

  /** @brief Delivers frames samples (48 kHz) in each handler call, before start(); 0 (the default) delivers one chunk at a time. */
  void setDeliveryFrames( int frames ) noexcept { m_deliveryFrames = std::max( 0, frames ); }

  /** @brief The voice also talks from now on, at talk_dbfs (SyntheticVoiceSignal::setTalk()). */
  void setTalk( float talk_dbfs ) { m_signal.setTalk( talk_dbfs ); }

  /** @brief The voice talks in turns (SyntheticVoiceSignal::setTurns()), counted on this source's clock from start(); turn 0 always talks. */
  void setTalkTurns( int turn, int turn_msecs, int overlap_msecs ) noexcept
  {
    m_talkTurn = turn;
    m_talkTurnMsecs = turn_msecs;
    m_talkOverlapMsecs = overlap_msecs;
  }

  /** @brief What the room adds to every chunk before it is delivered: the speaker's echo, a hum, noise. */
  void setEchoPath( std::shared_ptr<SyntheticEchoPath> path ) { mp_echoPath = std::move( path ); }

  /** @brief When each mark was emitted, on the clock, in fractional milliseconds. */
  [[nodiscard]] QList<double> markEmissionMsecs() const;

  [[nodiscard]] int marksSent() const noexcept { return static_cast<int>( m_signal.markStartFrames().size() ); }

private:
  int m_chunkFrames;
  int m_deliveryFrames = 0;
  AudioPreciseClock m_clock;
  SyntheticVoiceSignal m_signal;
  QTimer* mp_timer = nullptr;
  SamplesHandler m_handler;
  bool m_active = false;
  double m_startMsecs = 0.0;
  int m_talkTurn = 0;
  int m_talkTurnMsecs = 0;
  int m_talkOverlapMsecs = 0;
  std::vector<float> m_chunk;
  std::vector<float> m_batch; ///< The chunks kept for the next delivery, with delivery frames set
  std::shared_ptr<SyntheticEchoPath> mp_echoPath;
};

#endif // MM_SYNTHETICAUDIOSOURCE_H
