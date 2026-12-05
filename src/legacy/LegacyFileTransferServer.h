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

#ifndef MM_LEGACYFILETRANSFERSERVER_H
#define MM_LEGACYFILETRANSFERSERVER_H

#include "ChatMessageAttachment.h"
#include "FileTransferRecord.h"
#include "FileTransferState.h"
#include "LegacyFileInfo.h"
#include "LegacyFileOfferLookup.h"
#include "LegacyFileTransferConfig.h"
#include "LegacyFileTransferPeer.h"
#include "LegacyFileTransferRecord.h"

#include <QHash>
#include <QSet>
#include <QHostAddress>
#include <QList>
#include <QPointer>
#include <QTcpServer>
#include <QUuid>

#include <functional>
#include <optional>

class LegacyDatabase;

/**
 * @class LegacyFileTransferServer
 * @brief The legacy file transfer engine: the old file port's listener, the registry of offers made and received, and the LegacyFileTransferPeers moving the bytes.
 *
 * The port of the old `FileTransfer` (a `QTcpServer` on 6476) with the
 * old `Core::sendFileToUser()`/`parseFileMessage()` bookkeeping folded
 * in, and nothing of the old download queue: Core caps concurrency before
 * a request ever reaches this class. Owned by LegacyManager on the network
 * thread; every call and signal is on that thread.
 *
 * **Two registries, one table.** An offer this side made
 * (registerOutgoingOffer(), a Send record: our file id, password and
 * port, the source path) is what an old peer presents on the file port;
 * an offer an old peer made (registerIncomingOffer(), a Receive record:
 * their id, password, host and port) is what startDownload() dials.
 * Both are rows of `legacy_file_transfers` in `beelegacy.db` (through
 * the LegacyDatabase the owner hands over, or memory only without one),
 * so a restart can still answer an old peer's late download or resume a
 * paused one. A row leaves when its transfer completes, is canceled or
 * is forgotten (rejected); a failed one stays for a retry.
 *
 * **Reports, not records, toward Core**: transferStateChanged(),
 * transferProgress() and transferCompleted() carry Core's own
 * FileTransferState and direction, so Core keeps its `file_transfers`
 * row from them and never learns the old protocol.
 */
class LegacyFileTransferServer : public QTcpServer, public LegacyFileOfferLookup
{
  Q_OBJECT
public:
  explicit LegacyFileTransferServer( const LegacyFileTransferConfig& config, QObject* parent = nullptr );
  ~LegacyFileTransferServer() override;

  /** @brief The database rows are read from and written to; not owned, may be null (memory only). Set before loadPersisted(). */
  void setDatabase( LegacyDatabase* database ) noexcept;

  /** @brief Our circles changed: every later file-port HELLO carries them and judges the peer's by them, as the chat connections do. */
  void setLocalCircles( const CircleList& circles );

  /** @brief Reads every persisted record; called by the owner once the database is open. */
  void loadPersisted();

  /**
   * @brief Listens on the configured port; when it is taken, on a port a persisted offer of ours names; else on any free port (the old `FileTransfer::startListener()`).
   *
   * **The persisted offers' ports come before any port**: an old client that
   * received an offer before a network or application restart holds that
   * offer's port and dials it whenever its user accepts, and nothing sends it
   * the offer again. Where 6476 stays taken -- a 5.x client on the same
   * machine, the usual migration setup -- the fallback port of the previous
   * run is normally free again, so taking it back keeps those offers
   * reachable. A `BEE-FILE` sent after the restart carries whatever port this
   * ends on (outgoingOffer()).
   * @return False if no port could be bound.
   */
  bool start();

  /** @brief Stops listening and drops every active transfer without a report: Core pauses its rows on its own when the peers go. */
  void stop();

  /** @return The port offers announce: the bound one, 0 when not listening. */
  [[nodiscard]] quint16 listenPort() const;

  /** @brief The download folder for downloads not started yet; one under way finishes where it began. */
  void setDownloadFolderPath( const QString& folder_path );

  /**
   * @brief Registers a file this side offers to peer_uuid as message_id and returns the offer to put on the wire.
   *
   * Mints the old file id and password, computes the old metadata hash
   * of name, size and date, and announces listenPort(); call after
   * start(). A second registration of the same key replaces the first.
   * @param message_id The attachment's ChatMessage id; with peer_uuid it is the offer's key.
   * @param peer_uuid The recipient's uuid.
   * @param local_path The file to send; it must be readable now.
   * @param file_name The name the peer sees, without its folder.
   * @param size The file's size in bytes.
   * @param mime_type The file's MIME type; the old content type is derived from it.
   * @param last_modified The file's modification time, UTC, from which the old metadata hash is made.
   * @param chat_private_id The old group's private id for a group chat, empty for a 1:1 chat.
   * @param content_sha256 The real content hash, sent as the 14th sub-field; empty to send none.
   * @param is_voice_message True for a voice note: the offer carries the `VoiceMessage` flag.
   * @param duration_ms A voice note's length in milliseconds; ignored (the offer carries -1) when is_voice_message is false.
   * @return The offer; invalid (id 0) when local_path cannot be read or the database refused the row.
   */
  LegacyFileInfo registerOutgoingOffer( const QUuid& message_id, const QUuid& peer_uuid, const QString& local_path, const QString& file_name, qint64 size,
                                        const QString& mime_type, const QDateTime& last_modified, const QString& chat_private_id, const QByteArray& content_sha256,
                                        bool is_voice_message, qint64 duration_ms );

  /** @brief registerOutgoingOffer() from a native attachment: name, size, mime, kind and content hash from it, the modification date from disk -- now for a file BeeBEEP made (no local_path), streamed from the vault. Core::legacyFileOffered()'s slot. */
  void registerOffer( const QUuid& message_id, const QUuid& peer_uuid, const QString& local_path, const ChatMessageAttachment& attachment );

  /**
   * @brief Offers a voice note BeeBEEP holds in the vault: as the WAV a 5.x plays when wav_sha256 is given, else as recorded.
   *
   * **Kept when already there**: a record of this key from an earlier run
   * stays as it is -- its id and password are what the old side may
   * already hold -- so the message posted again at a start finds its
   * offer unchanged. The WAV is made again when the old side asks
   * (uploadBytesRequested() with convert), never kept with the offer.
   * @param message_id The attachment's ChatMessage id; with peer_uuid it is the offer's key.
   * @param peer_uuid The recipient's uuid.
   * @param attachment The note as the chat holds it: its hash names it in the vault, its size is what progress is reported in.
   * @param wav_size The WAV's size; ignored when wav_sha256 is empty.
   * @param wav_sha256 The WAV's SHA-256, what the bytes made at the request must match; empty to offer the note as recorded.
   */
  void registerVoiceOffer( const QUuid& message_id, const QUuid& peer_uuid, const ChatMessageAttachment& attachment, qint64 wav_size, const QByteArray& wav_sha256 );

  /**
   * @brief Registers an offer received from peer_uuid, to be dialed at peer_host and offer.hostPort on startDownload().
   * @return False for an invalid offer or a null host.
   */
  bool registerIncomingOffer( const QUuid& message_id, const QUuid& peer_uuid, const QHostAddress& peer_host, const LegacyFileInfo& offer );

  [[nodiscard]] std::optional<LegacyFileTransferRecord> record( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction ) const;
  /**
   * @brief The offer made to peer_uuid as message_id, as it goes on the wire now: the registered one, with this engine's current port.
   *
   * **The port is not part of the offer's identity**: a registered offer
   * outlives the engine that made it -- it is reloaded from
   * `legacy_file_transfers` after a network or application restart -- but a
   * restarted engine may not get its port back (start()). The id and the
   * password stay; only hostPort is the engine's at send time.
   * @return Nothing when no offer was registered, or while the engine is not
   * listening: a `BEE-FILE` naming port 0 could never be dialed.
   */
  [[nodiscard]] std::optional<LegacyFileInfo> outgoingOffer( const QUuid& message_id, const QUuid& peer_uuid ) const override;
  [[nodiscard]] std::optional<QUuid> outgoingMessageId( quint64 file_id, const QUuid& peer_uuid ) const override;
  [[nodiscard]] std::optional<LegacyFileInfo> incomingOffer( const QUuid& message_id, const QUuid& peer_uuid ) const override;

  /**
   * @brief Starts (or resumes) downloading a registered incoming offer, from requested_offset.
   *
   * **Its partial is named at the first start**, and kept in the record:
   * FileTransferDestination::uniquePath() in the download folder and
   * ".beepart", created there at once, so the next download of the same
   * name takes another. **The message's, never the content's**: two
   * offers of one file are two downloads. **A voice note downloads into
   * memory**, from its first byte whatever requested_offset says, never a
   * partial (LegacyFileTransferPeer::startDownloadInMemory()): it is handed
   * over whole by transferReceivedInMemory() and settled by
   * settleReceivedInMemory().
   * @return False when no such offer is registered, a transfer of it is already running, or no partial can be made for it.
   */
  bool startDownload( const QUuid& message_id, const QUuid& peer_uuid, qint64 requested_offset );

  /**
   * @brief Whether the peer is a pre-native BeeBEEP 6 met as a 5.x (LegacyCodec::isPreNativeNewGeneration()), said by
   * its chat connection once its HELLO is accepted: a download dialed to it then announces the 5.x protocol it admits.
   *
   * **Deliberately in memory only**: no download starts without the peer's chat connection, which says it again.
   */
  void setPeerPreNative( const QUuid& peer_uuid, bool pre_native );

  /**
   * @brief Answers transferReceivedInMemory(): kept, the last chunk is confirmed and the transfer completes (transferCompleted(), no path); not kept, it fails.
   *
   * Nothing happens when the download is no longer running (dropped
   * meanwhile: the old side asks or offers again).
   */
  void settleReceivedInMemory( const QUuid& message_id, const QUuid& peer_uuid, bool kept );

  /** @brief Pauses the running transfer of that key, in either direction; nothing happens if none runs. */
  void pause( const QUuid& message_id, const QUuid& peer_uuid );

  /** @brief Cancels the running transfer of that key, if any, and forgets its records; a download's partial is deleted. */
  void cancel( const QUuid& message_id, const QUuid& peer_uuid );

  /** @brief Cancels every running transfer with peer_uuid and forgets every record for it, offers included: that identity is no BeeBEEP 5 peer any more. */
  void cancelEverythingWith( const QUuid& peer_uuid );

  /** @brief Drops the record of that key without a report: the transfer was rejected, or Core already knows it is over. */
  void forget( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction );

  /**
   * @brief Answers uploadBytesRequested(): the peer waiting for that key's bytes is granted them, or refused when they are empty or not the content offered.
   * @param message_id The offer's message id.
   * @param peer_uuid Whom it was offered to.
   * @param bytes The whole file from the vault; empty when the vault has none.
   */
  void grantUploadBytes( const QUuid& message_id, const QUuid& peer_uuid, const QByteArray& bytes );

  /** @brief Advances every running transfer's timeouts; driven by the owner's shared tick. */
  void onTickEvent();

  [[nodiscard]] int activeTransfers() const noexcept { return m_peers.size(); }

  /**
   * @brief Asked for each connection to the file port before a peer is made for it: an empty answer admits it, any other
   *        says why it is closed at once.
   *
   * The owner gives the same door as the main port's: the block list, the administrator's list and the handshake
   * caps, counted together with pendingFrom() and pendingCount(). None set admits every connection.
   */
  using Admission = std::function<QString( const QHostAddress& host, quint16 port )>;
  void setAdmission( Admission admission ) { m_admission = std::move( admission ); }

  /** @brief Connections to the file port from host whose upload request is not taken yet: what a handshake cap counts. */
  [[nodiscard]] qsizetype pendingFrom( const QHostAddress& host ) const;
  /** @brief The same, from every host together. A transfer under way counts in neither. */
  [[nodiscard]] qsizetype pendingCount() const;
  [[nodiscard]] int recordCount() const noexcept { return m_records.size(); }

signals:
  /** @brief A transfer moved to state: Requesting, Transferring, Paused, Failed or Canceled; Completed comes as transferCompleted(). */
  void transferStateChanged( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, FileTransferState state );

  /** @brief bytes_transferred of the file are on disk (Receive) or confirmed by the peer (Send). */
  void transferProgress( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, qint64 bytes_transferred );

  /**
   * @brief An old peer asks for a file BeeBEEP made (an offer with no local path): its bytes are wanted from the vault, answered by grantUploadBytes().
   *
   * **Asked, never held with the offer**: an offer may wait days for its
   * answer, and the bytes are read only when the peer is there for them.
   * With convert_to_wav, content_hash names a voice note whose WAV is what
   * grantUploadBytes() must be given (registerVoiceOffer()).
   */
  void uploadBytesRequested( const QUuid& message_id, const QUuid& peer_uuid, const QByteArray& content_hash, bool convert_to_wav );

  /** @brief A voice note downloaded into memory is whole: bytes, to be kept and answered by settleReceivedInMemory(). Its last chunk is not confirmed yet. */
  void transferReceivedInMemory( const QUuid& message_id, const QUuid& peer_uuid, const QByteArray& bytes );

  /** @brief Every byte moved; local_path is the complete partial (Receive) or the source (Send), empty for a voice note downloaded into memory. The record is already gone. */
  void transferCompleted( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, const QString& local_path );

protected:
  void incomingConnection( qintptr socket_descriptor ) override;

private:
  [[nodiscard]] static QString keyFor( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction );
  [[nodiscard]] LegacyFileTransferPeer* runningPeer( const QUuid& message_id, const QUuid& peer_uuid ) const;
  [[nodiscard]] quint64 mintFileId();
  /** @brief The ports our persisted offers were made on, newest offer first, each once, the configured port left out (start()). */
  [[nodiscard]] QList<quint16> offeredPorts() const;
  void store( const LegacyFileTransferRecord& record );

  /** @brief A new partial for record's download, created empty (see startDownload()); empty when none can be made. */
  [[nodiscard]] QString makePartial( const LegacyFileTransferRecord& record ) const;
  void remove( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction );
  LegacyFileTransferPeer* createPeer();
  void dropPeer( LegacyFileTransferPeer* peer );
  void onUploadRequested( LegacyFileTransferPeer* peer, const QUuid& peer_uuid, const LegacyFileInfo& request );
  void onPeerStateChanged( LegacyFileTransferPeer* peer, LegacyFileTransferPeer::State state );
  void onPeerCompleted( LegacyFileTransferPeer* peer );
  void onPeerFinished( LegacyFileTransferPeer* peer );

  LegacyFileTransferConfig m_config;
  LegacyDatabase* mp_database{ nullptr };
  QHash<QString, LegacyFileTransferRecord> m_records;
  QList<LegacyFileTransferPeer*> m_peers;
  QSet<QUuid> m_preNativePeers; ///< setPeerPreNative(): the peers a download dials as a 5.x.
  QHash<LegacyFileTransferPeer*, QHostAddress> m_inboundHosts; ///< The peers made by incomingConnection(), by the normalized address they came from.
  Admission m_admission;
  QHash<QString, QPointer<LegacyFileTransferPeer>> m_peersAwaitingBytes; ///< By keyFor() of the Send record: granted when grantUploadBytes() answers.
  quint64 m_nextFileId{ 0 };
};

#endif // MM_LEGACYFILETRANSFERSERVER_H
