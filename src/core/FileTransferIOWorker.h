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

#ifndef MM_FILETRANSFERIOWORKER_H
#define MM_FILETRANSFERIOWORKER_H

#include "CoreTypes.h"

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QPair>
#include <QString>
#include <QUuid>

class QFile;
class QIODevice;

/**
 * @class FileTransferIOWorker
 * @brief Owns every device a file transfer chunk stream reads from or writes to -- a person's file, or the bytes of one BeeBEEP made -- meant to live on its own dedicated thread, never Core's.
 *
 * **Why this exists**: `QFile::read()`/`write()` calls inline in
 * `Core`'s own chunk-streaming methods would run on `Core`'s (== the
 * UI's) event loop. Most writes are far below a millisecond, but now and
 * then one hits a disk-I/O tail-latency stall, and the event loop that
 * issued it stalls just as long. **Deliberately not the Network
 * thread**: that thread's single event loop already serves every
 * connected peer's socket at once, so a slow disk operation there would
 * head-of-line-block every other peer's traffic too, trading one
 * bottleneck for a worse one. A dedicated thread isolates exactly that
 * risk and nothing else.
 *
 * Every method here is a slot or a signal -- `Core` never touches a
 * QFile this class owns directly, only ever requests work and reacts to
 * its completion. This is also what keeps the synchronous file-transfer
 * tests of `Core` working unmodified: Qt's `AutoConnection` decides
 * queued-vs-direct delivery from the sender and receiver's *actual*
 * thread affinity at emit time, not at `connect()` time (Core and
 * NetworkManager rely on this same fact). A test that constructs a bare
 * `Core` plus a `FileTransferIOWorker` without ever calling
 * `moveToThread()` on the latter gets fully synchronous, same-thread
 * delivery for free; only `ServiceHost` (the real app) actually moves
 * this object to its own `QThread`, at which point every connection
 * here upgrades itself to queued automatically.
 *
 * Chunk reordering is never a correctness concern for callers of this
 * class: `readChunk()`/`writeChunk()` are always addressed by an explicit
 * byte offset, not a sequence counter, so a caller issuing several
 * requests before the first one's completion arrives (the entire point of
 * moving this off Core's thread -- Core does not wait for one chunk
 * before requesting the next) works correctly regardless of the order
 * completions actually arrive back in.
 */
class FileTransferIOWorker : public QObject
{
  Q_OBJECT

public:
  explicit FileTransferIOWorker( QObject* parent = nullptr );

  /**
   * @brief Closes and deletes every QFile handle still open -- a transfer left dangling by an abrupt shutdown, not a per-transfer cleanup path (that's closeSendFile()/closeReceiveFile()).
   */
  ~FileTransferIOWorker() override;

public slots:
  /**
   * @brief Opens local_path read-only for a Send-side transfer, keyed by (message_id, peer_uuid) -- one independent handle per recipient, matching a group send's own per-recipient sessions.
   *
   * A pre-existing handle for the same key (a re-request, e.g. after a
   * reconnect) is replaced, not leaked. On failure, emits
   * sendFileOpenFailed() and leaves no handle registered -- a readChunk()
   * request already queued behind this one still gets a well-defined
   * chunkReadCompleted(ok=false) rather than being silently dropped.
   * Never seeks: readChunk() always seeks to its own explicit offset
   * before reading, so there is nothing useful to seek to yet at open
   * time.
   *
   * **The person's original is checked against the offer** when
   * modified_msecs is not 0 (SendSourceCheck): here, and again when a read
   * reaches its last byte. An edited one opens nothing and emits
   * sendSourceChanged(); one gone is sendFileOpenFailed(), as before.
   * @param size The size offered: with modified_msecs, what the file must still be.
   * @param modified_msecs The original's last change at the offer (FileTransferRecord::sourceModifiedMsecs); 0 checks nothing (a voice note's own recording).
   */
  void openSendFile( const QUuid& message_id, const QUuid& peer_uuid, const QString& local_path, FileSizeType size, qint64 modified_msecs );

  /**
   * @brief Opens a Send-side transfer of a file BeeBEEP made, over bytes from the vault -- a QBuffer, keyed by (message_id, peer_uuid) as openSendFile()'s.
   *
   * **One copy per content, however many recipients**: bytes is
   * implicitly shared, so every recipient's buffer reads the same data,
   * and the hash's count of open buffers says when this side lets it go
   * -- sendBytesReleased() at the last close. A pre-existing handle for
   * the same key is replaced, as openSendFile()'s. Never fails.
   * @param content_hash The bytes' content hash: what the hold is counted by.
   * @param bytes The whole file, already checked against content_hash.
   */
  void openSendBytes( const QUuid& message_id, const QUuid& peer_uuid, const QByteArray& content_hash, const QByteArray& bytes );

  /** @brief Closes and forgets the (message_id, peer_uuid) handle opened by openSendFile() or openSendBytes(), if any -- pause/cancel/reject/completion. */
  void closeSendFile( const QUuid& message_id, const QUuid& peer_uuid );

  /**
   * @brief Reads up to size bytes starting at offset from the (message_id, peer_uuid) handle, reporting the result via chunkReadCompleted().
   *
   * ok is false either because no such handle is open (never opened,
   * already closed, or the open itself failed) or because fewer than
   * size bytes could actually be read -- both are the same "this transfer
   * cannot continue" outcome from the caller's point of view.
   */
  void readChunk( const QUuid& message_id, const QUuid& peer_uuid, FileSizeType offset, qint64 size );

  /**
   * @brief Opens local_path for a fresh Receive-side transfer, truncating it to empty -- keyed by message_id alone (a single installation only ever receives one copy of a given message).
   * @see openReceiveFileForResume() for the reopen-an-existing-partial-file counterpart.
   */
  void openReceiveFile( const QUuid& message_id, const QString& local_path );

  /**
   * @brief Reopens an existing partial file for a paused/restart-survived Receive-side transfer at the smaller of truncate_to_offset and its size on disk, truncated there, and reports that offset via receiveFileOpenedForResume().
   *
   * Opened `ReadWrite`, not `WriteOnly`: `QFile::resize()` (the actual
   * truncation) requires the file already be open, and unlike
   * openReceiveFile()'s fresh case there is real, already-good data before
   * truncate_to_offset that a `WriteOnly|Truncate` open would destroy.
   *
   * **Never past the bytes on disk**: a file shorter than its checkpoint
   * (a lost page cache; before the unbuffered writes, a crash) resumes
   * from its own size -- resizing up to the checkpoint would pad it with
   * zeros the hash check then refuses. A missing file is created empty
   * and resumes from 0. The size is read here, on this thread: Core
   * never touches the file.
   */
  void openReceiveFileForResume( const QUuid& message_id, const QString& local_path, FileSizeType truncate_to_offset );

  /**
   * @brief Opens a Receive-side transfer of size bytes in memory, keyed by message_id: a voice note, never a file -- writeChunk() fills it, takeReceiveBuffer() hands it over.
   *
   * **The whole size at once**, zeroed: a chunk past a gap lands at its
   * place as it does in a file. At most
   * ChatMessageAttachment::c_maxVoiceMessageBytes; past it,
   * receiveFileOpenFailed(). Nothing survives a close, a pause or a
   * restart: such a note is asked again from 0.
   */
  void openReceiveBuffer( const QUuid& message_id, FileSizeType size );

  /** @brief Hands over message_id's bytes received in memory and forgets them: receiveBufferTaken(), with empty bytes when none were held. */
  void takeReceiveBuffer( const QUuid& message_id );

  /** @brief Closes and forgets the message_id handle opened by openReceiveFile()/openReceiveFileForResume(), or the bytes of openReceiveBuffer(), if any -- pause/cancel/fail/completion. */
  void closeReceiveFile( const QUuid& message_id );

  /**
   * @brief Closes the message_id handle, as closeReceiveFile() does, then removes local_path: a failed download whose bytes are worth nothing.
   *
   * **Here, not on Core's thread**: the handle lives here, and a file still
   * open cannot be removed on every system; a write queued before this runs
   * first, one queued after finds no handle. **Only a partial**
   * (FileTransferDestination::isPartialPath()): a path not ending in
   * ".beepart" is a file this side did not make, and stays.
   */
  void discardReceiveFile( const QUuid& message_id, const QString& local_path );

  /**
   * @brief Writes data at offset into the message_id handle, reporting the result via chunkWriteCompleted().
   *
   * **Reported only once the kernel holds it**: a receive file is opened
   * QIODevice::Unbuffered, so a chunk reported written is never still in
   * QFile's own buffer -- a write of 16 KiB or less would wait there for
   * the next seek, Core would acknowledge and checkpoint it, and a crash
   * would lose it below its checkpoint. No fsync: a crashed process, not
   * a lost machine.
   * @param message_id the QUuid of the message.
   * @param offset starting point byte of the chunk.
   * @param data the data in the chunk.
   * @param is_last Passed straight through to chunkWriteCompleted() -- this class has no opinion on what the caller does once the last chunk lands, only that it knows which one it was.
   */
  void writeChunk( const QUuid& message_id, FileSizeType offset, const QByteArray& data, bool is_last );

signals:
  /** @brief openSendFile() could not open local_path for reading -- see error_message (QFile::errorString()). */
  void sendFileOpenFailed( const QUuid& message_id, const QUuid& peer_uuid, const QString& error_message );

  /** @brief The person's original was edited since the offer: found at openSendFile() or before the last chunk; nothing more is read from it. */
  void sendSourceChanged( const QUuid& message_id, const QUuid& peer_uuid );

  /** @brief The last buffer over content_hash's bytes closed (openSendBytes()): this side holds them no more. */
  void sendBytesReleased( const QByteArray& content_hash );

  /** @brief The outcome of one readChunk() request -- data is empty and meaningless when ok is false. */
  void chunkReadCompleted( const QUuid& message_id, const QUuid& peer_uuid, FileSizeType offset, const QByteArray& data, bool ok );

  /** @brief openReceiveFileForResume() opened the partial file and truncated it to offset, the smaller of the checkpoint it was given and the file's size: the transfer resumes from there. */
  void receiveFileOpenedForResume( const QUuid& message_id, FileSizeType offset );

  /** @brief openReceiveFile()/openReceiveFileForResume() could not open/resize local_path -- see error_message (QFile::errorString()). */
  void receiveFileOpenFailed( const QUuid& message_id, const QString& error_message );

  /** @brief takeReceiveBuffer()'s answer: the bytes received in memory for message_id; empty when none were held. */
  void receiveBufferTaken( const QUuid& message_id, const QByteArray& bytes );

  /** @brief The outcome of one writeChunk() request -- bytes_written is 0 and meaningless when ok is false. */
  void chunkWriteCompleted( const QUuid& message_id, FileSizeType offset, qint64 bytes_written, bool ok, bool is_last );

private:
  using SendKey = QPair<QUuid, QUuid>;

  /** What a checked send's original must still be: openSendFile()'s path, size and modified_msecs. */
  struct SendSource
  {
    QString path;
    FileSizeType size{ 0 };
    qint64 modifiedMsecs{ 0 };
  };

  /** @brief Deletes the key's send device, if any, and lets its bytes go when it was the last over them (sendBytesReleased()). */
  void dropSendDevice( const SendKey& key );

  /** Send-side devices, one per (message_id, peer_uuid): a QFile (openSendFile()) or a QBuffer (openSendBytes()). */
  QHash<SendKey, QIODevice*> m_sendDevices;

  /** What each checked send's original must still be; absent for an unchecked one and for every buffer. */
  QHash<SendKey, SendSource> m_sendSources;

  /** The content hash each buffer reads (openSendBytes()); absent for a file. */
  QHash<SendKey, QByteArray> m_sendBytesHashes;

  /** How many open buffers read each content hash's bytes. */
  QHash<QByteArray, int> m_sendBytesHolds;

  /** Receive-side handles, opened by openReceiveFile()/openReceiveFileForResume(), one per message_id. */
  QHash<QUuid, QFile*> m_receiveFiles;

  /** Receive-side bytes held in memory (openReceiveBuffer()), one per message_id: a voice note's, at its whole size. */
  QHash<QUuid, QByteArray> m_receiveBuffers;
};

#endif // MM_FILETRANSFERIOWORKER_H
