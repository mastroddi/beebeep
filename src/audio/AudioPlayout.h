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

#ifndef MM_AUDIOPLAYOUT_H
#define MM_AUDIOPLAYOUT_H

#include "AudioClock.h"
#include "AudioPlaybackBackendInterface.h"
#include "AudioPlayoutConfig.h"
#include "SmartPlayoutFill.h"
#include "SpscRing.h"

#include <QList>

#include <functional>
#include <memory>
#include <span>
#include <vector>

class PlayoutClock;

/**
 * @class AudioPlayout
 * @brief Plays a voice on a steady clock of its own and hands it to the sound device through a ring, whatever batches the device pulls.
 *
 * A sound server pulls on its own quantum: PipeWire's default is 8192
 * samples, 170 ms at once, and a Bluetooth headset or a power-saving
 * profile can hold it there. A jitter buffer pulled at that pace sees
 * frames arrive in bursts and plays them in bursts -- it reads as a buffer
 * far above its target, and drops what it should have played. So the
 * source (a call's receive pipeline) is asked for samples **on a steady
 * tick** (PlayoutClock), exactly the clock the jitter buffer was designed
 * for, and what it gives goes into a lock-free ring (SpscRing) **the device
 * drains** from its own thread at its own pace (deviceFiller()). A pull the
 * ring cannot serve whole plays silence for the rest: an underrun, counted.
 *
 * **The ring holds about one device batch, measured**: each pull says what
 * it asked and what it found, and SmartPlayoutFill adds ticks when a pull
 * ran short and skips one when every pull of a window found far more than
 * it needed -- the device's batch changing, and the two clocks drifting
 * apart. The cost is the device's own buffering, now explicit: about one
 * batch more of delay than a device that pulls little and often.
 *
 * **Paced or pumped**: a real call paces the tick with a timer; a test
 * pumps it from its own clock, as it pumps the synthetic devices.
 *
 * The tick runs on the thread that created the playout (a call's media
 * thread); deviceFiller() runs on whatever thread the device pulls from.
 * The two share only the two rings.
 */
class AudioPlayout
{
public:
  /** @brief Fills every sample of the span with what plays next: the tick's source (a receive pipeline's fill()). */
  using Source = std::function<void( std::span<float> samples )>;
  /** @brief Told each pull of the device, on the tick's thread: when the device asked (the playout's clock) and how much. */
  using PullObserver = std::function<void( double at_msecs, int frames )>;

  /** @brief How many of each figure the statistics keep, the oldest dropped. */
  static constexpr int c_maxSamples = 1000;
  /** @brief Device pulls the ring to the tick holds: far more than come between two ticks. */
  static constexpr int c_pullRecords = 512;

  explicit AudioPlayout( const AudioPlayoutConfig& config, bool paced = true, AudioPreciseClock clock = monotonicMsecsPrecise );
  ~AudioPlayout();

  AudioPlayout( const AudioPlayout& ) = delete;
  AudioPlayout& operator=( const AudioPlayout& ) = delete;
  AudioPlayout( AudioPlayout&& ) = delete;
  AudioPlayout& operator=( AudioPlayout&& ) = delete;

  /** @brief Starts the tick, the first at once: source is asked for one tick of samples each time, more or none as the ring needs. */
  void start( Source source );
  /** @brief Stops the tick; the device's filler keeps draining what the ring holds, then plays silence. */
  void stop();

  /** @brief Who is told each pull, as the tick drains them (the speaker's judge of its buffer); empty: nobody. */
  void setPullObserver( PullObserver observer ) { m_pullObserver = std::move( observer ); }

  /**
   * @brief The filler a playback backend is started with: it drains the ring, silence for what is missing.
   *
   * **A new device starts unprimed**: until a tick has seen one of its pulls served whole, a short one is the start
   * (the ring still filling, a device asking its first buffer in several pulls at once), not an underrun. Call it only
   * while no device pulls, before the backend's start().
   */
  [[nodiscard]] AudioPlaybackBackendInterface::SamplesFiller deviceFiller();

  /** @brief Runs every tick due by the clock now: a pumped playout's step. */
  void pump();

  [[nodiscard]] const AudioPlayoutConfig& config() const noexcept { return m_config; }

  /** @brief The time between two pulls of the device: its pace. */
  [[nodiscard]] const QList<double>& devicePullMsecs() const noexcept { return m_pullMsecs; }
  /** @brief What each pull asked, in 48 kHz samples: the device's batch. */
  [[nodiscard]] const QList<double>& devicePullFrames() const noexcept { return m_pullFrames; }
  /** @brief The samples the device asked for since its deviceFiller(), as the tick has seen them: its rate, against the clock. */
  [[nodiscard]] qint64 devicePulledFrames() const noexcept { return m_pulledFrames; }
  /** @brief The largest pull of the device since its deviceFiller(): its batch. */
  [[nodiscard]] int deviceLargestPullFrames() const noexcept { return m_largestPullFrames; }
  /** @brief Pulls of a primed device the ring could not serve whole: silence played. */
  [[nodiscard]] qint64 deviceUnderruns() const noexcept { return m_underruns; }
  /** @brief What the ring held at each tick, before writing. */
  [[nodiscard]] const QList<double>& ringFillMsecs() const noexcept { return m_ringFillMsecs; }
  /** @brief Ticks written besides the tick's own, for a short ring. */
  [[nodiscard]] qint64 ticksAdded() const noexcept { return m_fill.added(); }
  /** @brief Ticks not written, for a long or full ring. */
  [[nodiscard]] qint64 ticksSkipped() const noexcept { return m_fill.skipped(); }
  /** @brief The lowest margin of the device's recent pulls, corrected to now: what its earliest pull would leave. */
  [[nodiscard]] double lowestMarginMsecs() const noexcept;
  /** @brief Times the tick started a new schedule, held up too long to catch up. */
  [[nodiscard]] int tickResyncs() const noexcept;

private:
  /** @brief One pull of the device as the device's thread saw it, handed to the tick. */
  struct DevicePull
  {
    double atMsecs = 0.0;
    int frames = 0;
    int fillBefore = 0;
    bool whole = false; ///< The ring served all it asked
  };

  void onTick();
  /** @brief The device's thread: the ring into out, silence for the rest, the pull recorded. */
  void consume( std::span<float> out );
  static void noteSample( QList<double>& samples, double value );

  AudioPlayoutConfig m_config;
  AudioPreciseClock m_clock;
  int m_tickFrames;
  std::unique_ptr<PlayoutClock> mp_tick;
  Source m_source;
  PullObserver m_pullObserver;
  SpscRing<float> m_ring;            ///< The tick writes, the device reads
  SpscRing<DevicePull> m_pulls;      ///< The device writes, the tick reads
  SmartPlayoutFill m_fill;           ///< The tick's only, as everything below
  bool m_primed = false;             ///< A tick has seen a pull of this device served whole
  std::vector<float> m_tickSamples;
  double m_lastPullMsecs = -1.0;
  QList<double> m_pullMsecs;
  QList<double> m_pullFrames;
  QList<double> m_ringFillMsecs;
  qint64 m_underruns = 0;
  qint64 m_pulledFrames = 0;
  int m_largestPullFrames = 0;
};

#endif // MM_AUDIOPLAYOUT_H
