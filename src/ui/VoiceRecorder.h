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

#ifndef MM_VOICERECORDER_H
#define MM_VOICERECORDER_H

#include "CoreTypes.h"
#include "VoiceRecorderObserverInterface.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QUuid>

#include <functional>

class MicrophoneAccess;
class VoiceRecorderBackendInterface;
class QSettings;

/**
 * @class VoiceRecorder
 * @brief QML-facing recording controller for a WhatsApp-style voice note.
 *
 * A thin QObject taking the VoiceRecorderBackendInterface it records through by
 * reference (QtMultimediaVoiceRecorderBackend in production, a small in-memory
 * fake in the tests) -- same construction shape as
 * FileTransferController/SystemTrayController, not a hardware dependency of its
 * own. Implements VoiceRecorderObserverInterface privately purely to translate
 * its plain callbacks into real Qt signals QML can bind to; nothing outside
 * this class ever sees that interface.
 *
 * Owns the one piece of policy the backend itself knows nothing about:
 * enforcing `VoiceMessage/MaxDurationSeconds` (default and ceiling 300 s,
 * ChatMessageAttachment::c_maxVoiceMessageSeconds) by calling stop() on itself once
 * onDurationChanged() crosses it -- the backend just keeps recording
 * until told otherwise.
 *
 * **A finished note is held here, in memory, under a token**
 * (finished( token, ... )), until it is sent (takeHeld()) or thrown away
 * (discardPreview()): never a file. One per conversation that shows a
 * preview; the composer's player reads it (heldBytes()) to play it back.
 * A note never sent is lost at quit, by design.
 */
class VoiceRecorder : public QObject, private VoiceRecorderObserverInterface
{
  Q_OBJECT
  Q_PROPERTY( QObject* user READ user NOTIFY userChanged )

public:
  /**
   * @brief Asks the rate a note for chat_id is recorded at (Core::voiceNoteBitrateFor(), through CoreClient), then calls then with it -- unless context is gone.
   *
   * Asked once per recording, when it starts: the rate stays for the note's whole length.
   */
  using BitrateChooser = std::function<void( VNumber chat_id, int configured_bitrate_bps, QObject* context, std::function<void( int bitrate_bps )> then )>;

  /** @brief The most notes held at once: one per conversation showing a preview, far more than any screen shows; past it the oldest goes, so a note no screen will ever send or discard never piles up. */
  static constexpr int c_maxHeld = 8;

  /** @brief The person's rate when `VoiceMessage/BitrateBps` says none: about 3 KB a second. */
  static constexpr int c_defaultBitrateBps = 24000;

  /**
   * @param backend The recording engine to actually use. Not owned; must outlive this object.
   * @param settings Backing store for `VoiceMessage/MaxDurationSeconds` and `VoiceMessage/BitrateBps` -- see maxDurationSeconds()'s and configuredBitrateBps()'s own doc comments. Not owned; must outlive this object.
   * @param bitrate_chooser Empty: every note at configuredBitrateBps(), nothing asked.
   * @param parent Optional QObject parent.
   */
  explicit VoiceRecorder( VoiceRecorderBackendInterface& backend, QSettings& settings, BitrateChooser bitrate_chooser = {}, QObject* parent = nullptr );

  /** @brief True from a successful start() until the backend confirms the end: finished()/recordingFailed() fires, or a cancel()-ed recording is confirmed gone. */
  [[nodiscard]] bool isRecording() const noexcept;

  /**
   * @brief Reads the configured maximum recording duration, in seconds, from `VoiceMessage/MaxDurationSeconds` -- default 300, ChatMessageAttachment::c_maxVoiceMessageSeconds, which the key can only lower.
   * @return The configured value, at most the ceiling, or the default if never set.
   */
  [[nodiscard]] int maxDurationSeconds() const;

  /** @brief How long before maxDurationSeconds() the recording bar says what is left. */
  static constexpr int c_countdownSeconds = 30;

  /**
   * @brief The whole seconds left to record at elapsed_ms, for the recording bar's countdown: 1 to c_countdownSeconds in its last c_countdownSeconds, 0 before them and once the cap is reached.
   *
   * Rounded up, so "1 second left" is the last one and never "0 seconds
   * left". Read by the bar at each durationChanged(): the key may have
   * been edited since the recording began, and the stop follows the same
   * maxDurationSeconds().
   */
  [[nodiscard]] Q_INVOKABLE int countdownSeconds( qint64 elapsed_ms ) const;

  /**
   * @brief What the screen reader is told when the recording stops at maxDurationSeconds() (stoppedAtCap()), translated.
   *
   * In minutes when the cap is a whole number of them ("at most 5
   * minutes"), in seconds otherwise ("at most 45 seconds", "at most 90
   * seconds"): never a rounded figure the recording did not last.
   */
  [[nodiscard]] Q_INVOKABLE QString capStopAnnouncement() const;

  /** @brief The person's rate, `VoiceMessage/BitrateBps` (c_defaultBitrateBps when unset): what a note is recorded at unless the chooser lowers it. */
  [[nodiscard]] int configuredBitrateBps() const;

  /**
   * @brief Asks access too before a recording: on Windows a microphone turned off in Settings records silence.
   *
   * Refused there, start() emits microphonePermissionDenied() and records nothing. Must outlive this object.
   */
  void setMicrophoneAccess( MicrophoneAccess* access ) noexcept;

  /**
   * @brief Starts recording, requesting microphone permission first if this installation has never been asked.
   *
   * A no-op if already recording, or while the permission is being asked.
   * Qt::PermissionStatus::Denied (already refused, or refused just now in
   * response to the request this triggers) emits microphonePermissionDenied()
   * and never starts anything; Granted (already, or just now) proceeds
   * straight to the backend.
   *
   * **Deliberately queued** while a stop() or cancel() waits for the
   * backend's confirmation: the new recording begins as soon as the old one
   * is done. Dropped instead, the caller -- a composer that already shows
   * "recording" after its trash button and a quick tap on the microphone --
   * would wait for a recording that never comes, its Stop doing nothing.
   *
   * **The rate is asked first** (the chooser), once: a stop() or cancel()
   * while the answer is on its way is kept and done as soon as the
   * recording has started, so the composer gets the finished() or the
   * silence it expects.
   * @param chat_id The chat the note is for: its recipients' links choose the rate. ID_INVALID: the person's rate.
   * @param user Who records: the conversation, user() until the recording is over. Refused while another one's is not.
   */
  Q_INVOKABLE void start( VNumber chat_id = ID_INVALID, QObject* user = nullptr );

  /**
   * @brief Who start()-ed the recording not over yet: null when there is none, or who started it did not say.
   *
   * **One microphone for every conversation**: more than one may be alive,
   * each in a window of its own. While one records the others' microphone
   * button is off, and a conversation takes only what it recorded itself.
   */
  [[nodiscard]] inline QObject* user() const noexcept;

  /** @brief Stops recording, keeping what was captured -- finished() follows once the backend confirms. A no-op if not currently recording. */
  Q_INVOKABLE void stop();

  /**
   * @brief Stops recording and discards it -- no finished() signal follows, and what was recorded goes once the backend confirms the stop.
   *
   * A no-op if not currently recording.
   */
  Q_INVOKABLE void cancel();

  /**
   * @brief Throws away a finished()-ed note the person chose not to send, from ConversationScreen.qml's preview "Delete" or a conversation closed with one.
   *
   * Distinct from cancel(): that discards a recording still in progress;
   * this one a note already held. A no-op for a token not held.
   * @param token What finished() reported.
   */
  Q_INVOKABLE void discardPreview( const QUuid& token );

  /** @brief The bytes of the note held as token, still held; empty for a token not held. */
  [[nodiscard]] QByteArray heldBytes( const QUuid& token ) const;

  /** @brief The name the note held as token is sent under: "voice-<token>.ogg" (".m4a" for the platform's AAC); empty for a token not held. */
  [[nodiscard]] QString heldName( const QUuid& token ) const;

  /** @brief The note held as token, let go: what is sent. Empty for a token not held (taken already, or discarded). */
  [[nodiscard]] QByteArray takeHeld( const QUuid& token );

  /** @brief How many notes are held now: what a test checks is back to none. */
  [[nodiscard]] int heldCount() const noexcept { return static_cast<int>( m_held.size() ); }

signals:
  void userChanged();

  /** @brief The recording's own elapsed duration so far -- relayed from VoiceRecorderObserverInterface::onDurationChanged() verbatim. */
  void durationChanged( qint64 duration_ms );

  /** @brief A stop()-ed (never a cancel()-ed) recording is done and held as token; token, duration_ms and waveform are what FileTransferController::sendVoiceMessage() takes. */
  void finished( const QUuid& token, qint64 duration_ms, const QByteArray& waveform );

  /** @brief Recording could not proceed, or failed partway through -- see VoiceRecorderObserverInterface::onRecordingFailed()'s own doc comment for the kinds of reason. */
  void recordingFailed( const QString& reason );

  /** @brief Microphone permission is (now, or already) denied -- start() did not, and will not, begin recording. */
  void microphonePermissionDenied();

  /**
   * @brief The recording reached maxDurationSeconds() and stops by itself (finished() follows as for a stop()); never for a stop() or a cancel() of the person's.
   *
   * What the screen reader is told (capStopAnnouncement()), the preview
   * appearing being enough for the eye.
   */
  void stoppedAtCap();

private:
  void beginRecording();
  /** @brief The backend started at bitrate_bps (lowered: below the person's rate); then a stop() or cancel() kept while the rate was asked. */
  void startBackend( int bitrate_bps, bool lowered );
  void endRecording();
  void setUser( QObject* user );
  /** @brief Nothing recorded, asked or queued any more: nobody's microphone. */
  void releaseUserWhenIdle();

  // VoiceRecorderObserverInterface
  void onDurationChanged( qint64 duration_ms ) override;
  void onRecordingFinished( const QByteArray& bytes, qint64 duration_ms, const QByteArray& waveform ) override;
  void onRecordingFailed( const QString& reason ) override;

  VoiceRecorderBackendInterface& m_backend;
  QSettings& m_settings;
  MicrophoneAccess* mp_microphoneAccess = nullptr;
  BitrateChooser m_bitrateChooser;
  QPointer<QObject> m_user;
  bool m_userSaid = false; // m_user null for one gone, not for one never said
  VNumber m_chatId = ID_INVALID; // start()'s, kept for a queued start
  bool m_askingPermission = false;
  bool m_askingBitrate = false;
  bool m_stopWhenStarted = false;   // stop() while the rate was asked
  bool m_cancelWhenStarted = false; // cancel() while the rate was asked
  bool m_isRecording = false;
  bool m_stopping = false; // stop() or cancel() sent, the backend's confirmation not yet back
  bool m_cancelled = false;
  bool m_startQueued = false; // start() called while m_stopping: begins once the confirmation is back
  QHash<QUuid, QByteArray> m_held; // the finished notes not sent or discarded yet, by token
  QList<QUuid> m_heldOrder;        // m_held's tokens, oldest first: what c_maxHeld lets go

};

inline QObject* VoiceRecorder::user() const noexcept { return m_user; }

#endif // MM_VOICERECORDER_H
