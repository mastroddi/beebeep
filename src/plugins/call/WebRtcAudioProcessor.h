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

#ifndef MM_WEBRTCAUDIOPROCESSOR_H
#define MM_WEBRTCAUDIOPROCESSOR_H

#include "AudioProcessorInterface.h"
#include "HumNotchFilter.h"

#include <QList>

#include <memory>
#include <optional>

struct CallConfig;

/**
 * @class WebRtcAudioProcessor
 * @brief The call's voice processing: a mains hum notched out, then webrtc-audio-processing's echo canceller (AEC3), high-pass filter, noise suppressor and gain.
 *
 * One per call, on the media thread: processRender() takes each 10 ms chunk
 * the playout writes for the speaker -- the canceller's reference --
 * processCapture() each 10 ms chunk of the microphone, cleaned in place.
 * Which modules run is the call's settings' (CallConfig); with none on, a
 * call takes the pass-through instead (isWanted()).
 *
 * **Deliberately the hum out before the canceller** (HumNotchFilter, on the
 * capture side only): a headset's hum at the echo's own level keeps AEC3's
 * linear filter from learning the room, and the far end's first words come
 * back. The render reference stays what the speaker plays: the notches
 * become part of the echo path AEC3 learns, a short one.
 *
 * **Deliberately AEC3's own delay estimator**: the stream delay told
 * (setStreamDelayMsecs(), the playout ring's fill plus half of what each
 * device moves at once) only places the canceller's render buffer at its start and at
 * its resets, and the estimator follows the real echo within about 500 ms
 * of it -- a sound server's buffers are measured, never known exactly.
 *
 * **Render and capture arrive at their own paces** (the playout's steady
 * tick, the microphone's bursts at a large quantum): AEC3 queues up to a
 * second of render chunks between two capture chunks, so no interleaving
 * is done here.
 */
class WebRtcAudioProcessor : public AudioProcessorInterface
{
public:
  /** @brief How many chunk costs the statistics keep, the oldest dropped. */
  static constexpr int c_maxCostSamples = 1000;
  /** @brief How many capture chunks the levels before and after the processor are averaged over: one second. */
  static constexpr int c_levelWindowChunks = 100;

  explicit WebRtcAudioProcessor( const CallConfig& config );
  ~WebRtcAudioProcessor() override;

  WebRtcAudioProcessor( const WebRtcAudioProcessor& ) = delete;
  WebRtcAudioProcessor& operator=( const WebRtcAudioProcessor& ) = delete;
  WebRtcAudioProcessor( WebRtcAudioProcessor&& ) = delete;
  WebRtcAudioProcessor& operator=( WebRtcAudioProcessor&& ) = delete;

  /** @brief True if the settings turn on at least one module: else the pass-through does the same for nothing. */
  [[nodiscard]] static bool isWanted( const CallConfig& config ) noexcept;
  /** @brief The name told to the far end, without making one. */
  [[nodiscard]] static QString libraryName();

  /** @brief False if the library refused to start: the call then takes the pass-through. */
  [[nodiscard]] bool isValid() const noexcept { return mp_apm != nullptr; }

  void processCapture( std::span<float> chunk ) override;
  void processRender( std::span<float> chunk ) override;
  void setStreamDelayMsecs( int delay_msecs ) override;
  void reset() override;
  void captureDeviceChanged() override;
  [[nodiscard]] QString name() const override;

  /**
   * @brief The canceller's figures and the cost, for a call's statistics.
   *
   * aecErleDb and aecErlDb (the echo taken away, and the echo path's own
   * loss), aecDelayMsecs (the echo's delay the estimator found),
   * aecDivergentFraction, processorDelayHintMsecs (what it was told), and
   * processorCaptureP50/P99Msecs, processorRenderP99Msecs (the time one 10 ms
   * chunk takes), processorInDbfs and processorOutDbfs (the microphone's
   * mean level over the last second before and after the processor: in a
   * silence, what the suppressor took off a hum), humMainsHz (the mains
   * frequency whose hum is notched out, 0 for none); a figure the library
   * does not have yet is left out.
   *
   * **The library hands each figure once**, through a queue of one: read
   * at every statistics turn, a figure is the one of just after the
   * previous read; never read, it would stay the first chunk's.
   */
  [[nodiscard]] QVariantMap statistics() const override;

private:
  struct Library;
  std::unique_ptr<Library> mp_apm;
  int m_delayMsecs = 0;
  bool m_echoCancellation = false;
  std::optional<HumNotchFilter> m_humFilter; ///< none when the setting is off
  QList<double> m_captureCostMsecs;
  QList<double> m_renderCostMsecs;
  QList<double> m_inEnergy;   ///< Each of the last capture chunks' mean square before the processor
  QList<double> m_outEnergy;  ///< ... and after it
  int m_errors = 0;
};

#endif // MM_WEBRTCAUDIOPROCESSOR_H
