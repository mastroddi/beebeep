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

#ifndef MM_AUDIOPROCESSORINTERFACE_H
#define MM_AUDIOPROCESSORINTERFACE_H

#include <QString>
#include <QVariantMap>

#include <span>

/**
 * @class AudioProcessorInterface
 * @brief What a call does to its voice between the microphone and the encoder: echo cancellation, noise suppression, gain.
 *
 * Both directions pass through it in chunks of exactly
 * AudioPipelineFormat::c_chunkFrames (10 ms), in place: the captured voice
 * (processCapture()) and the far end's voice as it is played
 * (processRender()) -- the echo canceller's reference, which must be what
 * the speaker really plays, so the render side sits where the playout's
 * tick takes each chunk for the speaker.
 *
 * **Deliberately an interface in the audio library, its real implementation
 * outside**: the canceller's library is the call's alone; the voice notes
 * and the tests take the pass-through.
 */
class AudioProcessorInterface
{
public:
  virtual ~AudioProcessorInterface() = default;

  /** @brief Processes one captured 10 ms chunk in place. */
  virtual void processCapture( std::span<float> chunk ) = 0;

  /** @brief Hands one 10 ms chunk about to be played to the processor, which may also change it in place. */
  virtual void processRender( std::span<float> chunk ) = 0;

  /** @brief The delay between a sample played and its echo captured, as far as the device buffers make it known. */
  virtual void setStreamDelayMsecs( int delay_msecs ) = 0;

  /** @brief Forgets every adaptive state, as at the start of a call. */
  virtual void reset() = 0;

  /** @brief The microphone is another device now: what was learnt of the old one's sound (its hum) is judged again. */
  virtual void captureDeviceChanged() {}

  /** @brief A short name of what runs, told to the far end ("pass-through", "webrtc-apm 2.1"). */
  [[nodiscard]] virtual QString name() const = 0;

  /** @brief What the processor measures of itself (the canceller's figures, its cost), for a call's statistics; empty by default. */
  [[nodiscard]] virtual QVariantMap statistics() const { return {}; }
};

#endif // MM_AUDIOPROCESSORINTERFACE_H
