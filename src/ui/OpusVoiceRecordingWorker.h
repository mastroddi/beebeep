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

#ifndef MM_OPUSVOICERECORDINGWORKER_H
#define MM_OPUSVOICERECORDINGWORKER_H

#include "AudioLevelMeter.h"
#include "HumNotchFilter.h"
#include "OpusEncoderConfig.h"
#include "VoiceWaveformBuilder.h"

#include <QAudioDevice>
#include <QByteArray>
#include <QObject>
#include <QString>

#include <functional>
#include <memory>
#include <span>
#include <vector>

class AudioCaptureBackendInterface;
class OggOpusWriter;
class OpusFrameEncoder;
class QBuffer;

/**
 * @class OpusVoiceRecordingWorker
 * @brief Records one voice note at a time on its own thread: microphone, Opus frames, an Ogg/Opus stream in memory, the waveform as it goes.
 *
 * Lives on OpusVoiceRecorderBackend's recording thread; every slot is
 * reached by a queued call and every signal crosses back the same way. The
 * capture backend is made by the factory on this thread, so a Qt audio
 * source belongs to it.
 *
 * **The waveform is built while recording**: each 20 ms frame's samples go
 * to a VoiceWaveformBuilder as they are encoded, so the bars are ready at
 * the stop -- no second pass decoding the note -- and each frame's level
 * is reported for a live meter.
 *
 * **A mains hum is notched out before the encoder** (HumNotchFilter, a fresh
 * one each note: a note has one microphone): a hum costs a VBR note bytes and
 * is heard in it; the meter, the waveform and the note all take the cleaned
 * samples. Nothing else is done to the voice, and without a hum nothing at
 * all: the samples reach the encoder as they came.
 */
class OpusVoiceRecordingWorker : public QObject
{
  Q_OBJECT
public:
  /** @brief Makes the microphone, on the worker's thread, at each start: the device start() was given (null: the system's default). */
  using CaptureFactory = std::function<std::unique_ptr<AudioCaptureBackendInterface>( const QAudioDevice& microphone )>;

  /** @brief How often durationChanged() and levelChanged() are emitted, in milliseconds of audio. */
  static constexpr int c_progressIntervalMsecs = 100;

  OpusVoiceRecordingWorker( CaptureFactory capture_factory, const OpusEncoderConfig& encoder_config, int waveform_bars,
                            QObject* parent = nullptr );
  ~OpusVoiceRecordingWorker() override;

public slots:
  /** @brief Starts a note from microphone, encoded at bitrate_bps for its whole length into memory; failed() if the microphone or the encoder cannot start. */
  void start( int bitrate_bps, const QAudioDevice& microphone );

  /** @brief Ends the note: the last frame padded, the stream finished, then finished() with its bytes. Nothing if not recording. */
  void stop();

signals:
  void durationChanged( qint64 duration_ms );
  void levelChanged( float level );
  void finished( const QByteArray& bytes, qint64 duration_ms, const QByteArray& waveform );
  void failed( const QString& reason );

private:
  void onSamples( std::span<const float> samples );
  bool encodeFrame();
  void abandon( const QString& reason );

  CaptureFactory m_captureFactory;
  OpusEncoderConfig m_encoderConfig;
  int m_waveformBars;
  std::unique_ptr<AudioCaptureBackendInterface> mp_capture;
  std::unique_ptr<OpusFrameEncoder> mp_encoder;
  std::unique_ptr<QBuffer> mp_buffer; ///< The note as it is encoded: memory only, dropped by abandon().
  std::unique_ptr<OggOpusWriter> mp_writer;
  std::unique_ptr<VoiceWaveformBuilder> mp_waveform;
  AudioLevelMeter m_level;
  HumNotchFilter m_humFilter;
  std::vector<float> m_frame;
  qint64 m_recordedSamples = 0;
  qint64 m_lastProgressSamples = 0;
  bool m_recording = false;
};

#endif // MM_OPUSVOICERECORDINGWORKER_H
