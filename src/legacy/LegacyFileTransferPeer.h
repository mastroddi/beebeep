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

#ifndef MM_LEGACYFILETRANSFERPEER_H
#define MM_LEGACYFILETRANSFERPEER_H

#include "LegacyConnectionSocket.h"
#include "LegacyFileInfo.h"
#include "LegacyFileTransferConfig.h"
#include "NetworkAddress.h"

#include <QBuffer>
#include <QFile>
#include <QObject>
#include <QUuid>

/**
 * @class LegacyFileTransferPeer
 * @brief One file transferred with an old BeeBEEP 5.x peer over the old file port, in either direction: the state machine of the old `FileTransferPeer`.
 *
 * A port of the old `FileTransferPeer` with `FileTransferUpload.cpp` and
 * `FileTransferDownload.cpp`, minus everything of the old `Settings` the port
 * dropped: resume is always on, there is no queue, no extension list, no
 * existing-file policy. Owns one LegacyConnectionSocket in raw-frame mode and
 * one QFile. The old class's `tr()` messages are gone: the state and the byte
 * count are the report, the owner turns them into Core's own.
 *
 * **Download** (startDownload()): dials the sender's file port, checks
 * that the HELLO belongs to the peer the offer came from, sends the
 * `BEE-FILE` request with the offer's id and password and the bytes the
 * partial already holds, reads the header, then writes every chunk to the
 * partial and confirms it. **Upload** (startUpload()): adopts a
 * descriptor the file listener accepted, waits for the request and hands
 * it to the owner as uploadRequested(); the owner answers with
 * grantUpload() or refuseUpload(), and the file is streamed
 * stop-and-wait, one chunk per confirmation.
 *
 * **A chunk is written before it is confirmed** -- the old code confirmed
 * first and wrote after. The wire is identical; only what a confirmation
 * promises changes, from "received" to "on disk", which is what the
 * sender's progress is worth.
 *
 * **A dropped socket during a transfer pauses, never fails**: the old
 * side's cancel is an abort, indistinguishable from a network drop, and
 * a resume from the partial costs nothing. The partial is deleted only on
 * cancel(), and never for an upload.
 *
 * **Pausing an upload just stops sending**: the old downloader has no
 * message for "the sender paused"; what it has is its own idle check,
 * which after `pongTimeout` sends a confirmation with the pause command,
 * and that is what turns this side Paused too. Slow, but it leaves the
 * old side cleanly paused instead of in error.
 */
class LegacyFileTransferPeer : public QObject
{
  Q_OBJECT
public:
  enum class Direction
  {
    Upload,
    Download
  };
  Q_ENUM( Direction )

  /** The old `FileTransferPeer::TransferState`, minus `Unknown`, `Queue` and `Starting` (this object exists only once started). */
  enum class State
  {
    Request,      ///< Dialing, handshaking, and sending (download) or waiting for (upload) the request.
    FileHeader,   ///< Download only: the request is sent, the header not yet received.
    Transferring,
    Pausing,      ///< The next confirmation carries the pause command (download), or nothing more is sent (upload).
    Completed,
    Failed,
    Canceled,
    Paused
  };
  Q_ENUM( State )

  /** Why a transfer ended in Failed. */
  enum class Failure
  {
    ConnectionFailed,  ///< The dial, the handshake or the socket failed before any byte of the file.
    Timeout,           ///< requestTimeoutMsecs passed without reaching the file bytes.
    PeerMismatch,      ///< The HELLO on the file port is not the peer the offer came from.
    Refused,           ///< The owner refused the request, or the peer canceled before any byte.
    InvalidData,       ///< A frame that is not the message or confirmation the state expects, or byte counts that do not add up.
    FileError          ///< The partial or the source file could not be opened, read, written or seeked.
  };
  Q_ENUM( Failure )

  explicit LegacyFileTransferPeer( const LegacyFileTransferConfig& config, QObject* parent = nullptr );
  ~LegacyFileTransferPeer() override;

  /** @brief Before a start: the peer is a pre-native BeeBEEP 6 (LegacyConnectionSocket::setPeerKnownPreNative()). */
  inline void setPeerKnownPreNative() noexcept { mp_socket->setPeerKnownPreNative(); }

  /**
   * @brief Starts downloading offer from the peer at address, resuming from what the partial already holds.
   * @param message_id The attachment's ChatMessage id, the owner's correlation key.
   * @param peer_uuid The uuid the offer came from; the HELLO on the file port must map to it.
   * @param address The peer's chat address with the offer's port.
   * @param offer The peer's offer as received: the file's name, size, id and password the peer expects back.
   * @param partial_path Where the bytes go: the owner's record of the offer names it when its download first starts, and that record is the one source of truth, so a resume writes where the download began.
   * @param requested_offset Core's checkpoint: the partial is truncated to it first, so nothing past what Core has recorded is ever trusted.
   */
  void startDownload( const QUuid& message_id, const QUuid& peer_uuid, const NetworkAddress& address, const LegacyFileInfo& offer, const QString& partial_path,
                      qint64 requested_offset );

  /**
   * @brief Starts downloading offer -- a voice note -- into memory, from its first byte: no partial, nothing on disk.
   *
   * **No resume**: a pause, a drop or a restart asks again from 0, and
   * nothing is kept in between. **The last chunk is not confirmed when it
   * lands**: receivedInMemory() hands the whole note over and the
   * confirmation waits for confirmReceived() (the owner has it safe) or
   * refuseReceived() -- until then the old side keeps the note as not
   * delivered, never as delivered to nobody.
   * @param message_id The attachment's ChatMessage id, the owner's correlation key.
   * @param peer_uuid The uuid the offer came from; the HELLO on the file port must map to it.
   * @param address The peer's chat address with the offer's port.
   * @param offer The peer's offer as received: the note's name, size, id and password the peer expects back.
   * @param max_bytes The most the note may be; a larger offer fails at once.
   */
  void startDownloadInMemory( const QUuid& message_id, const QUuid& peer_uuid, const NetworkAddress& address, const LegacyFileInfo& offer, qint64 max_bytes );

  /** @brief After receivedInMemory(): the owner keeps the note -- the last chunk is confirmed and the transfer completes. */
  void confirmReceived();

  /** @brief After receivedInMemory(): the owner could not keep the note -- the transfer fails, the last chunk never confirmed. */
  void refuseReceived();

  /** @brief Adopts an inbound connection on the file port and waits for the peer's request; uploadRequested() follows. */
  void startUpload( qintptr socket_descriptor );

  /**
   * @brief Answers uploadRequested(): streams local_path as file, from the position the request asked for.
   * @param message_id The attachment's ChatMessage id, the owner's correlation key.
   * @param file The offer as registered, its size and modification date refreshed from disk here; the header the peer gets.
   * @param local_path The file to stream: it must exist and be readable now, else the upload fails.
   */
  void grantUpload( const QUuid& message_id, const LegacyFileInfo& file, const QString& local_path );

  /**
   * @brief Answers uploadRequested() for a file BeeBEEP made: streams bytes, from the vault, as file -- never a file on disk.
   * @param message_id The attachment's ChatMessage id.
   * @param file The offer as registered: bytes must be its size, else the upload fails.
   * @param bytes The whole file.
   */
  void grantUploadBytes( const QUuid& message_id, const LegacyFileInfo& file, const QByteArray& bytes );

  /** @brief Answers uploadRequested() by closing the connection; the peer sees a failed request. */
  void refuseUpload();

  /** @brief Pauses after the chunk in flight; a no-op unless Transferring. */
  void pause();

  /** @brief Aborts the connection; a download's partial is deleted. */
  void cancel();

  /** @brief Applies the request timeout and the idle check; driven by the owner's shared tick. */
  void onTickEvent();

  [[nodiscard]] inline Direction direction() const noexcept { return m_direction; }
  [[nodiscard]] inline State state() const noexcept { return m_state; }
  [[nodiscard]] inline const QUuid& messageId() const noexcept { return m_messageId; }
  [[nodiscard]] inline const QUuid& peerUuid() const noexcept { return m_peerUuid; }
  [[nodiscard]] inline const LegacyFileInfo& fileInfo() const noexcept { return m_fileInfo; }
  [[nodiscard]] inline const NetworkAddress& networkAddress() const noexcept { return mp_socket->networkAddress(); }

  /** @return The partial (download) or the source file (upload). */
  [[nodiscard]] inline QString localPath() const { return m_file.fileName(); }

  /** @return Bytes of the file this side holds so far, the request's starting position included. */
  [[nodiscard]] inline qint64 bytesTransferred() const noexcept { return m_totalBytesTransferred; }

  [[nodiscard]] static bool isStopped( State state ) noexcept;


signals:
  /** @brief Upload only: the peer asked for this file; the owner answers with grantUpload() or refuseUpload(). */
  void uploadRequested( const QUuid& peer_uuid, const LegacyFileInfo& request );

  void stateChanged( LegacyFileTransferPeer::State state );

  /** @brief More of the file is on disk (download) or confirmed by the peer (upload). */
  void progress( qint64 bytes_transferred );

  /** @brief An in-memory download holds every byte (startDownloadInMemory()); answered by confirmReceived() or refuseReceived(). */
  void receivedInMemory( const QByteArray& bytes );

  void completed();
  void failed( LegacyFileTransferPeer::Failure failure );

  /** @brief The transfer reached a stopped state (isStopped()); the owner may delete this object. */
  void finished();

private slots:
  void onHandshakeCompleted( const LegacyHello& peer_hello );
  void onRawFrameReceived( const QByteArray& payload );
  void onSocketAbortRequested();
  void onSocketDisconnected();
  void onSocketError( QAbstractSocket::SocketError error );

private:
  void setState( State state );
  void complete();
  void fail( Failure failure );
  void setPaused();
  void closeAll();
  /** @brief Closes and empties an in-memory download's buffer: nothing of the note stays once the transfer ends, whichever way. */
  void releaseDownloadBuffer();
  [[nodiscard]] bool sendMessage( const LegacyMessage& message );

  /** @brief The rest of a grant, once mp_upload is set: the header from the requested position, then the stream; what names the file in the log. */
  void beginUpload( const QUuid& message_id, const LegacyFileInfo& file, qint64 requested_position, const QString& what );

  // Download
  void sendDownloadRequest();
  void onFileHeaderReceived( const QByteArray& payload );
  void onChunkReceived( const QByteArray& chunk );
  [[nodiscard]] bool sendConfirmation();

  // Upload
  void onUploadRequestReceived( const QByteArray& payload );
  void onConfirmationReceived( const QByteArray& payload );
  void sendChunk();

  LegacyFileTransferConfig m_config;
  LegacyConnectionSocket* mp_socket;
  Direction m_direction{ Direction::Upload };
  State m_state{ State::Request };
  QUuid m_messageId;
  QUuid m_peerUuid;
  LegacyFileInfo m_fileInfo;
  QFile m_file;
  QBuffer m_downloadBuffer;           ///< An in-memory download's bytes (startDownloadInMemory()).
  QIODevice* mp_download{ nullptr };  ///< What a download writes: m_file or m_downloadBuffer.
  bool m_lastConfirmationHeld{ false }; ///< An in-memory download is whole and waits for confirmReceived().
  QBuffer m_uploadBuffer;         ///< Upload of a file BeeBEEP made: its bytes (grantUploadBytes()).
  QIODevice* mp_upload{ nullptr }; ///< What an upload reads: m_file or m_uploadBuffer.
  qint64 m_bytesTransferred{ 0 };      ///< The chunk in flight: sent and awaiting confirmation (upload), or just received (download).
  qint64 m_totalBytesTransferred{ 0 }; ///< Bytes of the file this side holds, confirmed.
  qint64 m_startedMsecs{ 0 };          ///< For the request timeout.
  bool m_isStopped{ false };
};

#endif // MM_LEGACYFILETRANSFERPEER_H
