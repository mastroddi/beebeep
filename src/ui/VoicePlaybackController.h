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

#ifndef MM_VOICEPLAYBACKCONTROLLER_H
#define MM_VOICEPLAYBACKCONTROLLER_H

#include <QAudioDevice>
#include <QAudioOutput>
#include <QBuffer>
#include <QByteArray>
#include <QMediaPlayer>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QUuid>

#include <functional>

class VoiceRecorder;

class CoreClient;
class QSettings;

/**
 * @class VoicePlaybackController
 * @brief QML-facing playback for a WhatsApp-style voice note bubble.
 *
 * One shared instance per open ConversationScreen (a context property,
 * same as FileTransferController) rather than one QMediaPlayer per bubble
 * -- WhatsApp itself only ever plays one voice note at a time, starting a
 * second stops the first, which is exactly what routing every bubble's tap
 * through this one controller gives for free (togglePlayback() switching
 * currentMessageUuid() away from whatever was playing implicitly stops it).
 *
 * Deliberately a direct QMediaPlayer/QAudioOutput owner, not behind an
 * interface+fake seam the way VoiceRecorder's own hardware-facing classes
 * are: decoding and playing back an already-recorded file needs no real
 * audio *input* hardware, only whatever output device happens to exist (or
 * doesn't -- MessageBubble.qml's own video preview already accepts the same
 * "no automated coverage, manual verification only" limitation for embedded
 * media playback).
 *
 * Takes a CoreClient& purely to reach
 * requestVoiceMessagePlaybackBytes()/voiceMessagePlaybackBytesReady() --
 * once a voice attachment is Completed, its FileTransferRecord::localPath
 * is empty (see that field's own doc comment): there is no real file left
 * on disk to open directly, only encrypted bytes in beecache.db, fetched by
 * content hash. The decrypted bytes never touch disk here either -- fed
 * straight into an owned QBuffer and QMediaPlayer::setSourceDevice().
 *
 * **One global playback rate, remembered**: cyclePlaybackRate() steps
 * 1x -> 1.5x -> 2x -> 1x for whichever note is loaded and every note after
 * it, persisted as `VoiceMessage/PlaybackRate` -- someone who listens at
 * 1.5x does so for every note, not just the one they changed it on. Pitch
 * compensation is switched on wherever the backend offers it, so a faster
 * voice doesn't also get higher.
 *
 * **The composer's preview is played here too**, from VoiceRecorder's
 * memory (togglePreview(), playPreviewFrom()), under the recording's token
 * in place of a message uuid, always at 1x: one player, so a preview and a
 * bubble never sound together, and the note is never a file to point a
 * player at.
 *
 * **A note that plays to its end unloads itself** (currentMessageUuid()
 * back to null): the bubble returns to its idle look -- avatar instead of
 * the speed pill, total duration instead of elapsed time -- and the next
 * tap simply fetches it again.
 */
class VoicePlaybackController : public QObject
{
  Q_OBJECT
  Q_PROPERTY( QUuid currentMessageUuid READ currentMessageUuid NOTIFY currentMessageChanged )
  Q_PROPERTY( bool isPlaying READ isPlaying NOTIFY isPlayingChanged )
  Q_PROPERTY( qint64 positionMs READ positionMs NOTIFY positionChanged )
  Q_PROPERTY( qint64 durationMs READ durationMs NOTIFY durationChanged )
  Q_PROPERTY( qreal playbackRate READ playbackRate NOTIFY playbackRateChanged )

public:
  /**
   * @param core_client Answers this controller's own requestVoiceMessagePlaybackBytes() calls via voiceMessagePlaybackBytesReady(); not owned, must outlive this object.
   * @param settings Backing store for `VoiceMessage/PlaybackRate`; not owned, must outlive this object.
   * @param parent Optional QObject parent.
   */
  explicit VoicePlaybackController( CoreClient& core_client, QSettings& settings, QObject* parent = nullptr );

  /**
   * @brief Stops the player and takes the note and the output away from it before any member goes.
   *
   * **Deliberately explicit, not left to the member order**: ~QMediaPlayer
   * waits for its own threads, and until they stop they still read the
   * note from m_audioBuffer and play into m_audioOutput -- a conversation
   * closed a moment after a touch on a note's waveform crashed in them.
   * The members are declared so that the player goes first anyway; this
   * keeps it so when someone reorders them.
   */
  ~VoicePlaybackController() override;

  /** @brief Names the speaker a note plays on, asked as each note starts. */
  using DeviceProvider = std::function<QAudioDevice()>;
  /** @brief Plays each note on what provider names; the system's default while none is set. */
  void setDeviceProvider( DeviceProvider provider ) { m_deviceProvider = std::move( provider ); }

  /**
   * @brief A file name that tells the player the note's format, read from its first bytes: "voice.m4a", "voice.opus", "voice.wav", or an empty QUrl for anything else.
   *
   * **Why**: the note is handed to QMediaPlayer from memory, with no file
   * name, and Qt's AVFoundation backend (iOS, and macOS when chosen) then
   * guesses the format from the bytes and hands AVFoundation that guess as
   * the content's type, which it refuses -- "Failed to load media" for an
   * m4a the phone itself recorded. With a name ending in the right
   * extension it plays. Read from the bytes, not from the attachment's own
   * name: every caller -- a chat's bubble, the archive -- passes only the
   * content hash.
   */
  [[nodiscard]] static QUrl formatHintFor( const QByteArray& audio_bytes );

  /** @brief The voice note bubble currently loaded (playing or paused); a null QUuid if none. */
  [[nodiscard]] QUuid currentMessageUuid() const noexcept;

  /** @brief True only while actually playing -- false for paused, stopped, or nothing loaded. */
  [[nodiscard]] bool isPlaying() const;

  /** @brief Current playback position of currentMessageUuid(), in milliseconds. */
  [[nodiscard]] qint64 positionMs() const;

  /** @brief Total duration of currentMessageUuid(), in milliseconds -- 0 until the file is actually decoded far enough to know it. */
  [[nodiscard]] qint64 durationMs() const;

  /** @brief The current playback rate: 1.0, 1.5 or 2.0 -- see this class's own comment. */
  [[nodiscard]] qreal playbackRate() const noexcept;

  /**
   * @brief Plays message_uuid's own voice note (fetched by content_hash from beecache.db), or pauses/resumes it if already the one loaded.
   *
   * Tapping a different bubble than the one currently loaded switches to
   * it outright -- sets currentMessageUuid() immediately (so the tapped
   * bubble's icon flips to "loading" right away) and asks Core for that
   * content hash's decrypted bytes, arriving asynchronously via
   * onPlaybackBytesReady(); never queues or mixes two voice notes -- a
   * second tap on a *third* bubble before the first fetch even returns
   * simply changes which content_hash the eventual reply is checked
   * against (see onPlaybackBytesReady()'s own doc comment). Tapping the
   * same bubble again toggles play/pause without any new fetch.
   * @param message_uuid The bubble's own ChatMessage::messageUuid() -- MessageBubble.qml binds its play/pause icon to currentMessageUuid()/isPlaying() matching this.
   * @param content_hash The voice attachment's own contentHash (model.attachmentContentHash) -- beecache.db's own lookup key.
   */
  Q_INVOKABLE void togglePlayback( const QUuid& message_uuid, const QByteArray& content_hash );

  /** @brief Seeks the currently loaded voice note -- a no-op if currentMessageUuid() is null. */
  Q_INVOKABLE void seek( qint64 position_ms );

  /**
   * @brief Starts message_uuid's voice note at position_ms -- a tap or drag on a bubble's waveform.
   *
   * Seeks (and resumes, if paused) when that note is already the loaded
   * one; otherwise loads it exactly like togglePlayback() and starts from
   * position_ms once the player has the media.
   * @param message_uuid See togglePlayback().
   * @param content_hash See togglePlayback().
   * @param position_ms Where to start, in milliseconds.
   */
  Q_INVOKABLE void playFrom( const QUuid& message_uuid, const QByteArray& content_hash, qint64 position_ms );

  /** @brief Where togglePreview() and playPreviewFrom() read a held recording; not owned, must outlive this. */
  void setVoiceRecorder( VoiceRecorder* recorder ) noexcept { mp_voiceRecorder = recorder; }

  /**
   * @brief Plays the recording VoiceRecorder holds as token, at 1x, or pauses/resumes it if it is the one loaded.
   * @param token VoiceRecorder::finished()'s; currentMessageUuid() becomes it while loaded. A token not held plays nothing.
   */
  Q_INVOKABLE void togglePreview( const QUuid& token );

  /** @brief Starts the recording held as token at position_ms: the preview waveform's tap or drag. */
  Q_INVOKABLE void playPreviewFrom( const QUuid& token, qint64 position_ms );

  /** @brief Stops and unloads the recording held as token if it is the one loaded: before it is sent or thrown away. */
  Q_INVOKABLE void stopPreview( const QUuid& token );

  /** @brief Steps the playback rate 1x -> 1.5x -> 2x -> 1x, applies it to the loaded note and persists it. */
  Q_INVOKABLE void cyclePlaybackRate();

signals:
  void currentMessageChanged();
  void isPlayingChanged();
  void positionChanged();
  void durationChanged();
  void playbackRateChanged();

private slots:
  /**
   * @brief CoreClient::voiceMessagePlaybackBytesReady()'s own handler -- see togglePlayback()'s doc comment.
   *
   * Ignored outright if content_hash doesn't match m_pendingContentHash --
   * either a stale reply for a bubble the user has since tapped away from
   * (m_pendingContentHash was overwritten by a later togglePlayback() call
   * before this one's own reply arrived), or a reply to some other
   * component's own unrelated fetch (requestVoiceMessagePlaybackBytes()
   * has no reservation system of its own, see its own doc comment). `ok`
   * false leaves whatever was already loaded/playing untouched -- no error
   * surfaced to QML in v1, same "no equivalent polish planned" scope call
   * already made for recording's own progress bar.
   */
  void onPlaybackBytesReady( const QByteArray& content_hash, const QByteArray& plaintext_bytes, bool ok );

private slots:
  void onMediaStatusChanged( QMediaPlayer::MediaStatus status );

private:
  /** @brief Hands bytes to the player at rate and plays them: a fetched note's, or a held recording's. */
  void playBytes( const QByteArray& audio_bytes, qreal rate );

  /** @brief The load half of togglePlayback()/playFrom() for a note that isn't the loaded one yet. */
  void load( const QUuid& message_uuid, const QByteArray& content_hash, qint64 start_position_ms );

  CoreClient& m_coreClient;
  QSettings& m_settings;
  DeviceProvider m_deviceProvider;
  QAudioOutput m_audioOutput;
  QByteArray m_currentAudioBytes;    /**< Backing store for m_audioBuffer -- QBuffer does not own/copy this itself, so it must outlive playback. */
  QBuffer m_audioBuffer;
  QMediaPlayer m_player;             /**< After what it reads and plays into, so it goes first -- see the destructor. */
  QUuid m_currentMessageUuid;
  QByteArray m_pendingContentHash;   /**< The content_hash m_currentMessageUuid is currently waiting on a fetch for; cleared once that fetch's own reply is applied. */
  qint64 m_pendingStartPositionMs = 0; /**< Where a playFrom()-loaded note starts, applied once the player has loaded it. */
  qreal m_playbackRate = 1.0;
  VoiceRecorder* mp_voiceRecorder = nullptr; ///< The held recordings the preview plays; not owned.

};

#endif // MM_VOICEPLAYBACKCONTROLLER_H
