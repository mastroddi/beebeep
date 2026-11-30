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

#ifndef MM_VOICERECORDERBACKENDINTERFACE_H
#define MM_VOICERECORDERBACKENDINTERFACE_H

#include <QPermissions>
#include <QString>

#include <functional>

class QObject;
class VoiceRecorderObserverInterface;

/**
 * @class VoiceRecorderBackendInterface
 * @brief The actions VoiceRecorder needs to actually capture audio to a file.
 *
 * Deliberately a small BeeBEEP-owned abstraction rather than a direct
 * VoiceRecorder dependency on QMediaCaptureSession/QAudioInput/
 * QMediaRecorder -- mirrors BluetoothCentralBackendInterface's own rationale
 * (hardware-adjacent Qt classes with no virtual seam of their own): none of
 * the three real Qt Multimedia classes are designed for subclassing (leaf
 * classes backed by a platform plugin), and a headless test environment has no
 * real microphone to record from anyway. QtMultimediaVoiceRecorderBackend
 * implements this over the actual Qt Multimedia API, including format/codec
 * resolution (see its own class comment) -- a small in-memory fake implements
 * it for the tests, proven against VoiceRecorder's own logic without ever
 * touching real audio hardware.
 *
 * **Microphone permission deliberately lives here too**: QMicrophonePermission
 * is the same kind of seam-less platform API, and its answer depends on the
 * process as much as on the user -- on macOS a test runner with no bundle
 * Info.plist is always Denied, so VoiceRecorder calling it directly made its
 * own tests fail there and left the Undetermined/Denied branches untestable
 * everywhere.
 */
class VoiceRecorderBackendInterface
{
public:
  virtual ~VoiceRecorderBackendInterface() = default;

  /**
   * @brief Registers who gets told about recording progress/completion/failure.
   * @param observer Not owned; must outlive this backend or be cleared again before it is destroyed.
   */
  virtual void setObserver( VoiceRecorderObserverInterface* observer ) = 0;

  /**
   * @brief Starts recording a note, encoded however this backend sees fit (its codec and container are its own choice).
   *
   * **No file outlives the recording**: the note reaches
   * VoiceRecorderObserverInterface::onRecordingFinished() as bytes; a backend
   * that must record through a file (Qt Multimedia's recorder where it cannot
   * write to memory) reads and removes it before reporting, and removes it on
   * a failure too.
   * @param bitrate_bps The rate this recording is encoded at, fixed for its whole length (VoiceRecorder asks Core for it).
   * @param lowered True when bitrate_bps is below the person's own rate (a recipient over Bluetooth alone): a backend that otherwise keeps its platform's default rate applies this one.
   * @return True if recording actually started (false only for an immediate, synchronous failure, e.g. no audio input device available at all -- anything discovered later surfaces via onRecordingFailed() instead).
   */
  virtual bool startRecording( int bitrate_bps, bool lowered ) = 0;

  /** @brief Stops an in-progress recording; onRecordingFinished()/onRecordingFailed() follows. A no-op if nothing is recording. */
  virtual void stopRecording() = 0;

  /** @brief Whether this application may record from the microphone, as the platform answers right now without asking the user. */
  [[nodiscard]] virtual Qt::PermissionStatus microphonePermission() const = 0;

  /**
   * @brief Asks the user for microphone permission.
   * @param context Guards the callback: if it is destroyed before the platform answers, on_result is never called.
   * @param on_result Called once with true for Granted, false for anything else.
   */
  virtual void requestMicrophonePermission( QObject* context, std::function<void( bool granted )> on_result ) = 0;
};

#endif // MM_VOICERECORDERBACKENDINTERFACE_H
