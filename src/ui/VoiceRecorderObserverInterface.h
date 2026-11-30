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

#ifndef MM_VOICERECORDEROBSERVERINTERFACE_H
#define MM_VOICERECORDEROBSERVERINTERFACE_H

#include <QByteArray>
#include <QString>
#include <QtGlobal>

/**
 * @class VoiceRecorderObserverInterface
 * @brief The three events an VoiceRecorderBackendInterface reports about an in-progress or just-finished recording.
 *
 * Mirrors BluetoothLinkObserverInterface's own shape (one shared observer
 * interface, a handful of plain callbacks) for the same reason: the
 * backend that actually touches hardware (VoiceRecorderBackendInterface) has no
 * business owning Qt signal/slot machinery of its own -- VoiceRecorder is
 * the one place that translates these callbacks into real Qt signals for
 * QML.
 */
class VoiceRecorderObserverInterface
{
public:
  virtual ~VoiceRecorderObserverInterface() = default;

  /** @brief Reports the recording's own elapsed duration so far. */
  virtual void onDurationChanged( qint64 duration_ms ) = 0;

  /**
   * @brief Reports that a recording, previously stopped via VoiceRecorderBackendInterface::stopRecording(), is done: its whole encoded bytes, never a file left behind.
   * @param bytes The note as encoded (Ogg/Opus, or the platform's M4A); the backend keeps no copy of it.
   * @param duration_ms Total recorded duration.
   * @param waveform The recording's own bar amplitudes (ChatMessageAttachment::waveform); empty if they could not be computed -- never a reason to fail the recording.
   */
  virtual void onRecordingFinished( const QByteArray& bytes, qint64 duration_ms, const QByteArray& waveform ) = 0;
  /** @brief Reports that recording could not proceed at all (e.g. no audio input device, or no format this platform's backend can encode). */
  virtual void onRecordingFailed( const QString& reason ) = 0;
};

#endif // MM_VOICERECORDEROBSERVERINTERFACE_H
