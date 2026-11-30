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

#ifndef MM_CALLCONFIG_H
#define MM_CALLCONFIG_H

#include "AudioPlayoutConfig.h"
#include "JitterBufferConfig.h"
#include "OpusEncoderConfig.h"

#include <QString>
#include <QVariant>

#include <functional>

/**
 * @brief The call's numbers, `Plugins/net.beebeep.call/<name>` each: the codec's, the jitter buffer's, the devices' and the processor's.
 *
 * A plain holder filled by fromSettings() from whatever answers a key (the
 * host's PluginHostInterface::setting(): the administrator's rc file, then
 * the user's ini), every number brought inside its bounds.
 */
struct CallConfig
{
  /** @brief The largest buffer a device's stream is ever asked for, by the settings or by the adaptive buffer. */
  static constexpr int c_maxDeviceBufferMsecs = 500;

  /** @brief Answers one key of the plugin's own group, or the default given. */
  using Lookup = std::function<QVariant( const QString& key, const QVariant& default_value )>;

  OpusEncoderConfig encoder;     ///< bitrateBps, frameMsecs, complexity, inbandFec, expectedLossPercent, dtx, vbr
  int decoderComplexity = 0;     ///< 0..10: 5 and above deep concealment, 7 and above speech enhancement
  JitterBufferConfig jitter;     ///< jitterMinMsecs, jitterInitialMsecs, jitterMaxMsecs and the rest; frameMsecs follows the encoder's
  int captureBufferMsecs = 20;   ///< 10..500: what is asked of QAudioSource first; below the sound server's quantum the stream is underfed and the adaptive buffer grows it
  int playbackBufferMsecs = 20;  ///< 10..500: what is asked of QAudioSink first; below the sound server's quantum the stream is underfed and the adaptive buffer grows it
  bool measureMediaLag = false;          ///< a Debug build's only: the media thread's lag and busy spans in the statistics (the synthetic devices turn it on)
  bool adaptiveBuffer = true;            ///< a device found underfed is started again with twice its buffer, up to c_maxDeviceBufferMsecs
  int adaptiveBufferFirstWindowMsecs = 1000; ///< 250..60000: how long a device runs before its first judgement after a (re)start
  int adaptiveBufferWindowMsecs = 3000;  ///< 1000..60000: how long between two judgements of a device
  int adaptiveBufferBelowPercent = 95;   ///< 10..99: the share of real time under which a device is underfed
  int adaptiveBufferMinDeliveries = 4;   ///< 2..50: a device's deliveries (pulls) after its first that judging it by its deliveries needs
  int adaptiveBufferBurstGapMsecs = 2;   ///< 0..20: deliveries (pulls) closer than this are one batch handed over in pieces; 0 merges none
  AudioPlayoutConfig playout;    ///< playoutTickMsecs, playoutRingMsecs, playoutMarginMsecs, playoutWindowMsecs
  bool echoCancellation = true;  ///< webrtc's AEC3 on the microphone, the speaker's chunks as its reference
  bool humFilter = true;         ///< a mains hum (50/60 Hz and its harmonics to 300 Hz) found in the microphone and notched out before the canceller; nothing filtered without one
  bool highPassFilter = true;    ///< the processor's high-pass filter (about 80 Hz): the hum's fundamental, not its harmonics
  bool noiseSuppression = true;  ///< stationary noise (a hum, a fan) taken out of the microphone
  int noiseSuppressionLevel = 2; ///< 0..3: low, moderate, high, very high
  bool gainControl = true;       ///< AGC2's adaptive digital gain after the canceller and the suppressor (no analog control: Qt has no handle on the mixer)
  int gainControlInitialDb = 0;  ///< 0..30: the gain AGC2 starts a call with, before it has heard any speech
  int gainControlMaxDb = 30;     ///< 0..50: the most AGC2 ever adds
  QString audioBackend = QStringLiteral( "qt" ); ///< "qt", or "synthetic" -- a Debug build's only
  int markIntervalMsecs = 2000;  ///< 200..60000: the synthetic source's marks
  int syntheticPullFrames = 0;   ///< 0..32768: the synthetic speaker's batch in 48 kHz samples (8192: a sound server's default quantum); 0 pulls 10 ms at a time
  int syntheticCaptureFrames = 0; ///< 0..32768: the synthetic microphone's batch in 48 kHz samples, delivered at once; 0 delivers 10 ms at a time
  int syntheticTalkDbfs = -26;   ///< -120..0: the synthetic microphone talks, pink noise in a voice's rhythm at this peak level; -120: marks on a quiet background only
  int syntheticTalkTurn = 0;     ///< 0..2: 0 the synthetic voice talks all the time; 1 or 2 only in the first or the second of each pair of turns (two voices given 1 and 2 alternate)
  int syntheticTalkTurnMsecs = 2500; ///< 200..60000: one turn's length
  int syntheticTalkOverlapMsecs = 300; ///< 0..5000: how long a voice goes on into the other's turn
  int syntheticEchoMsecs = 0;    ///< 0..1000: the synthetic speaker heard by the synthetic microphone this much later (a room without headphones); 0: no echo path
  int syntheticEchoGainDb = -6;  ///< -60..0: how loud that echo is against what was played
  int syntheticHumDbfs = -120;   ///< -120..0: a 50 Hz mains hum with its harmonics added to the synthetic microphone; -120: none
  int syntheticNoiseDbfs = -120; ///< -120..0: white noise added to the synthetic microphone; -120: none
  int statsIntervalMsecs = 2000; ///< 500..60000: how often the far end is told what arrives
  int pathLostEndSecs = 10;      ///< 1..120: with no path at all this long, the call ends
  int deviceRestartMax = 3;      ///< 0..20: a device that stops by itself is started again at most this many times within deviceRestartWindowMsecs, then the call ends
  int deviceRestartWindowMsecs = 10000; ///< 1000..120000: the window deviceRestartMax counts in
  int qualityWindowMsecs = 6000;          ///< 2000..60000: the stretch of the call SmartCallQuality judges, the latest one
  int qualityFairConcealedPercent = 2;    ///< 0..100: frames concealed in the window, of those due, from which a direction is Fair
  int qualityPoorConcealedPercent = 8;    ///< 0..100: and from which it is Poor
  int qualityFairTargetMsecs = 150;       ///< 20..1000: the jitter buffer's target from which a direction is Fair (the network makes the voice wait)
  int qualityPoorTargetMsecs = 300;       ///< 20..1000: and from which it is Poor
  int qualityRecoverMsecs = 6000;         ///< 0..60000: how long a better verdict must hold before it is shown; a worse one is shown at once
  // The encoder adapted to what the far end hears (SmartCallBitrate): random loss raises the protection, a queue lowers the bitrate
  bool bitrateAdapt = true;               ///< off: the encoder keeps bitrateBps and expectedLossPercent for the whole call, as before
  int bitrateMinBps = 12000;              ///< 8000..64000: never below this (12 kbit/s keeps SILK wideband); bitrateBps is the ceiling
  int bitrateWindowMsecs = 6000;          ///< 2000..60000: the stretch of the far end's Stats judged, the latest one; nothing changes before one is full
  int bitrateDownLossPercent = 10;        ///< 1..100: frames lost or late in the window from which the loss is a queue's, and the bitrate goes down
  int bitrateDownTargetMsecs = 300;       ///< 20..1000: the far end's jitter target from which a queue is building, and the bitrate goes down
  int bitrateDownPercent = 75;            ///< 10..95: each step down keeps this share of the bitrate
  int bitrateDownGapMsecs = 4000;         ///< 0..60000: at most one step down this often, so the far end's next Stats can show its effect
  int bitrateUpLossPercent = 1;           ///< 0..100: a window is clean below this loss...
  int bitrateUpTargetMsecs = 150;         ///< 20..1000: ...and below this jitter target
  int bitrateUpHoldMsecs = 12000;         ///< 0..120000: clean this long before each step up, and before the protection comes down
  int bitrateUpStepBps = 2000;            ///< 500..16000: each step up adds this much, up to bitrateBps
  // The packet's duration adapted to the network (SmartCallPacketTime): a queue lengthens it before the bitrate goes down, heavy loss shortens it
  bool packetTimeAdapt = false;           ///< off: every packet keeps frameMsecs for the whole call; on only toward a far end that follows any duration
  int packetTimeMaxMsecs = 60;            ///< 20..60: never longer
  int packetTimeStepMsecs = 20;           ///< 20..40: each step lengthens or shortens by this much
  int packetTimeWindowMsecs = 6000;       ///< 2000..60000: the stretch of the far end's Stats judged; it starts again after every change
  int packetTimeLongerQueueMsecs = 120;   ///< 20..1000: the far end's jitter target less one packet from which a queue is building: one step longer
  int packetTimeShorterLossPercent = 5;   ///< 1..100: frames lost or late in the window from which, with a calm queue, the loss is random: one step shorter
  int packetTimeCalmQueueMsecs = 60;      ///< 0..1000: and the queue under which it is calm
  int packetTimeHoldMsecs = 12000;        ///< 0..120000: clean this long before each step back toward frameMsecs...
  int packetTimeHoldMaxMsecs = 120000;    ///< 0..600000: ...doubled after each step back the network undid within twice the hold, up to this; back to the base after this long with no step longer
  // Push-to-talk over one Bluetooth hop (SmartCallTalkMode::Way::PushToTalkData): one voice at a time in long frames
  int pttBitrateBps = 12000;              ///< 8000..64000: the encoder's bitrate on Bluetooth (wideband)
  int pttFrameMsecs = 60;                 ///< 20, 40 or 60: one frame; long frames, fewer messages
  int pttFramesPerMessage = 2;            ///< 1..8: frames in one message (120 ms): on Bluetooth the messages cost more than their bytes
  int pttJitterInitialMsecs = 300;        ///< 20..500: a burst starts this deep, unnoticed one way at a time
  int pttJitterMinMsecs = 200;            ///< 20..500
  int pttJitterMaxMsecs = 500;            ///< 20..500
  int pttMaxConcealFrames = 2;            ///< 1..50: past a burst's end, silence soon: no long concealment
  int pttBurstIdleMsecs = 1000;           ///< 200..10000: the far end's burst over Bluetooth is over after this long with nothing heard (a lost end)

  /**
   * @brief The key a device's remembered buffer is kept under, inside the plugin's group: "deviceBufferMsecs/<speaker|microphone>/<id>".
   *
   * The id is the device's own (QAudioDevice::id()), base64url without padding: some carry a '/' (a group in QSettings) or braces.
   */
  [[nodiscard]] static QString deviceBufferKey( bool microphone, const QByteArray& device_id );

  /** @brief Reads every number through lookup, clamped; an unknown audioBackend reads "qt". */
  [[nodiscard]] static CallConfig fromSettings( const Lookup& lookup );
};

#endif // MM_CALLCONFIG_H
