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

#ifndef MM_VOICEWAVEFORMEXTRACTOR_H
#define MM_VOICEWAVEFORMEXTRACTOR_H

#include "VoiceWaveformBuilder.h"

#include <QAudioDecoder>
#include <QByteArray>
#include <QObject>
#include <QString>
#include <QTimer>

#include <optional>

/**
 * @class VoiceWaveformExtractor
 * @brief Decodes a just-recorded voice note file and reports its bar amplitudes.
 *
 * QAudioDecoder in, VoiceWaveformBuilder out: QMediaRecorder exposes no
 * audio levels while recording, so the waveform the sender ships with the
 * offer (ChatMessageAttachment::waveform) is computed from the finished
 * file instead -- a two-minute note decodes in well under a second.
 *
 * **A waveform never blocks a voice note**: any decoder error, and a
 * decoder that neither finishes nor fails within c_timeoutMs, still
 * reports finished() -- with an empty waveform (the bubble then draws
 * flat bars). Deliberately no interface+fake seam around QAudioDecoder:
 * it needs no audio hardware, so its test decodes a real WAV file it
 * writes itself.
 */
class VoiceWaveformExtractor : public QObject
{
  Q_OBJECT

public:
  /** @brief How long extract() waits for the decoder before giving up with an empty waveform. */
  static constexpr int c_timeoutMs = 5000;

  explicit VoiceWaveformExtractor( QObject* parent = nullptr );

  /**
   * @brief Starts decoding file_path; finished() follows exactly once, asynchronously.
   *
   * Starting a new extraction while one is still running abandons the old
   * one without reporting it.
   * @param file_path The recorded audio file.
   * @param bar_count How many bars at most, see VoiceWaveformBuilder.
   */
  void extract( const QString& file_path, int bar_count );

signals:
  /**
   * @brief An extract() call is done.
   * @param file_path The path extract() was given.
   * @param waveform The bars, or empty if the file could not be decoded in time.
   */
  void finished( const QString& file_path, const QByteArray& waveform );

private slots:
  void onBufferReady();
  void onDecoderFinished();
  void onDecoderError( QAudioDecoder::Error error );
  void onTimeout();

private:
  void finish( const QByteArray& waveform );

  QAudioDecoder m_decoder;
  QTimer m_timeoutTimer;
  QString m_filePath;
  std::optional<VoiceWaveformBuilder> m_builder;

};

#endif // MM_VOICEWAVEFORMEXTRACTOR_H
