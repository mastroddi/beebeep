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

#ifndef MM_DATABASECACHE_H
#define MM_DATABASECACHE_H

#include "ChatArchive.h"
#include "ChatArchiveContent.h"
#include "ChatArchiveImportItem.h"
#include "DatabaseCipher.h"
#include "DatabaseConnection.h"
#include "VaultKind.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>
#include <QUuid>

/**
 * @class DatabaseCache
 * @brief Owns `beecache.db`, a second SQLite file holding encrypted attachment content kept out of `beebeep.db` on purpose.
 *
 * Deliberately a **separate file** from `beebeep.db`, not a second
 * table inside it: `beebeep.db` stays small and fast -- frequent,
 * latency-sensitive message/user/group reads and writes never have to
 * contend with, or get VACUUMed around, large binary blobs; a future
 * "clear cached media" affordance becomes "truncate/vacuum this one
 * file," not a targeted `DELETE` inside a shared file hoping `VACUUM`
 * eventually shrinks it.
 *
 * Same password as `beebeep.db` (`DatabasePasswordStore`'s own
 * already-resolved value, passed in at open() time by `ServiceHost` --
 * this class never resolves its own) but its own independently
 * bootstrapped salt: no benefit to sharing `DatabaseMain`'s own salt
 * across two separate `SecurityManager` instances, each with its own
 * derived-key cache. **No canary/wrong-password detection of its own**:
 * `beebeep.db`'s own `open()` already validates this exact password
 * before this class is ever asked to open anything (see
 * `ServiceHost::start()`), so a second validation dance here would be
 * pure duplication.
 *
 * **Scope, deliberately narrow**: the voice notes, the small thumbnail of
 * every picture sent or received (what keeps a chat's pictures in it once
 * the file itself is moved or deleted), and
 * the chat archives (an imported history and the thumbnails and voice
 * messages it shows). The attachments' own files stay on the file system.
 *
 * **An archive's media in tables of their own, not in the voice vault**:
 * a vault row is removed when no file transfer of `beebeep.db` names it
 * any more, which an archive's recording never has; with its own table,
 * referenced by the archives that show it, each lifecycle stays in one
 * file and neither can remove the other's rows. Playback reads both
 * (loadPlayableVoice()), so the player needs no second path.
 *
 * The connection (DatabaseConnection) and the encryption
 * (DatabaseCipher) are composed members, shared as classes with
 * DatabaseMain but never inherited. This class owns only its schema
 * (`cache_meta`, `voice_message_vault`, `attachment_thumbnails`,
 * `chat_archives`, `chat_archive_media`, `chat_archive_media_refs`), its
 * salt bootstrap and
 * the operations below.
 */
class DatabaseCache
{
public:
  DatabaseCache();
  ~DatabaseCache();

  // Each connection needs a unique QSqlDatabase connection name -- never
  // copied/moved, same reasoning DatabaseMain itself already follows.
  DatabaseCache( const DatabaseCache& ) = delete;
  DatabaseCache& operator=( const DatabaseCache& ) = delete;
  DatabaseCache( DatabaseCache&& ) = delete;
  DatabaseCache& operator=( DatabaseCache&& ) = delete;

  /**
   * @brief Opens (creating if needed) beecache.db at db_path, initializing its schema and encryption salt.
   * @param db_path Path to the cache database file (":memory:" for tests).
   * @param password Same password beebeep.db was just opened with -- already validated there, trusted here without a second check.
   * @return True if the file opened and its schema initialized successfully.
   */
  bool open( const QString& db_path, const QByteArray& password );

  /** @brief Closes the underlying SQLite connection. */
  void close();

  /** @brief True between a successful open() and close(). */
  [[nodiscard]] bool isOpen() const;

  /**
   * @brief Encrypts plaintext_bytes, a file BeeBEEP made, and stores it under content_hash with its kind, unless that hash is vaulted already.
   *
   * **Never rewritten**: the row is content-addressed, so the same hash is
   * the same bytes by definition, and a second save (a sent note is
   * vaulted when offered and again when its transfer completes) would
   * only encrypt and write the same hundreds of kilobytes a second time
   * and leave the first row's pages to reclaim. `updated_at` therefore
   * means "first stored", and the kind is the first save's.
   *
   * Proactively checks free disk space against the same
   * `DiskSpace::c_minimumFreeBytes` floor every other BeeBEEP write
   * already respects (one shared mental model, not a second threshold
   * system) -- declines outright rather than deferring in memory the way
   * `DatabaseMain::saveChatMessage()` does for its own, much smaller
   * rows, because a resident retry queue of multi-hundred-KB blobs would
   * bloat memory.
   * @param content_hash The SHA-256 digest of plaintext_bytes -- this table's own primary key and dedup identity.
   * @param plaintext_bytes The complete, unencrypted file content.
   * @param kind What BeeBEEP made it as, kept in clear beside it.
   * @return True if the row was written; false if declined for lack of disk space or on a genuine write failure.
   */
  [[nodiscard]] bool saveVaultEntry( const QByteArray& content_hash, const QByteArray& plaintext_bytes, VaultKind kind );

  /**
   * @brief Whether content_hash is vaulted -- a key read, no bytes decrypted, so a caller can skip a save it knows is a repeat.
   */
  [[nodiscard]] bool hasVaultEntry( const QByteArray& content_hash );

  /**
   * @brief Decrypts and returns a vaulted file's bytes, whatever its kind.
   * @param content_hash The SHA-256 digest previously passed to saveVaultEntry().
   * @return Decrypted bytes; a null QByteArray if content_hash was never vaulted, or on decryption failure.
   */
  [[nodiscard]] QByteArray loadVaultEntry( const QByteArray& content_hash );

  /**
   * @brief Deletes a vaulted file's encrypted bytes outright, by content_hash.
   * @param content_hash The SHA-256 digest to remove.
   * @return True if the delete statement executed (including a harmless no-op if nothing was vaulted under this hash), false on a genuine failure.
   */
  [[nodiscard]] bool removeVaultEntry( const QByteArray& content_hash );

  /**
   * @brief Deletes every vault row whose hash is not in referenced_hashes: the orphans a crash between a vault write and its transfer's row, or a failed eviction, left behind.
   *
   * Run once per start, from the hashes the file transfers of a kind
   * BeeBEEP made still name (`vault_kind <> 0`): a list of keys compared in memory, never a blob read, linear in
   * the vault's rows. The archives' media need no such sweep: an
   * archive's removal already deletes what no reference names.
   * @return How many rows were deleted, -1 when the connection is closed or a statement failed.
   */
  [[nodiscard]] int removeVaultEntriesExcept( const QSet<QByteArray>& referenced_hashes );

  // Attachment thumbnails

  /**
   * @brief Encrypts a picture attachment's thumbnail and stores it under content_hash, unless one is stored already.
   *
   * **Opaque bytes**: this class (and Core) never decode a picture -- the
   * interface makes the thumbnail and reads it back. **Keyed by the
   * attachment's own content hash**, like the voice vault, so one row
   * serves every message carrying the same picture, sent or received, and
   * is never rewritten. Declines, as the vault does, when the disk would
   * fall under `DiskSpace::c_minimumFreeBytes`.
   * @param content_hash The attachment's SHA-256 (ChatMessageAttachment::contentHash), not the thumbnail's.
   * @param thumbnail_bytes The encoded thumbnail.
   * @return True if the row was written or was there already; false if declined or on a write failure.
   */
  [[nodiscard]] bool saveAttachmentThumbnail( const QByteArray& content_hash, const QByteArray& thumbnail_bytes );

  /** @brief Whether a thumbnail is stored for content_hash -- a key read, nothing decrypted. */
  [[nodiscard]] bool hasAttachmentThumbnail( const QByteArray& content_hash );

  /**
   * @return The decrypted thumbnail bytes; a null QByteArray if none is stored for content_hash, or on decryption failure.
   */
  [[nodiscard]] QByteArray loadAttachmentThumbnail( const QByteArray& content_hash );

  /**
   * @brief Deletes the thumbnail stored for content_hash, if any.
   * @return True if the statement executed (a no-op for an unknown hash included), false on a failure.
   */
  [[nodiscard]] bool removeAttachmentThumbnail( const QByteArray& content_hash );

  /**
   * @brief Deletes every thumbnail whose hash is not in referenced_hashes -- the start's sweep, the twin of removeVaultEntriesExcept().
   * @return How many rows were deleted, -1 when the connection is closed or a statement failed.
   */
  [[nodiscard]] int removeAttachmentThumbnailsExcept( const QSet<QByteArray>& referenced_hashes );

  /**
   * @brief Gives the pages a delete freed back to the file system, in bounded passes, for at most max_msecs (0: one pass) -- DatabaseConnection::reclaimFreedPages().
   * @return The pages still on the freelist afterwards, -1 on failure.
   */
  [[nodiscard]] qint64 reclaimFreedPages( int max_msecs );

  /** @brief One pass of giving freed pages back, with no checkpoint -- DatabaseConnection::reclaimOnePass(). */
  [[nodiscard]] qint64 reclaimOnePass();

  /** @brief The pages on the freelist as last read, no statement -- DatabaseConnection::freePagesLeft(). */
  [[nodiscard]] qint64 freePagesLeft() const noexcept;

  /** @brief `wal_checkpoint(TRUNCATE)` now, whatever the switch -- DatabaseConnection::emptyWal(). */
  [[nodiscard]] bool emptyWal();

  /** @brief The WAL's size on disk now -- DatabaseConnection::walFileSize(). */
  [[nodiscard]] qint64 walFileSize() const;

  /** @brief The log every delete measured on beecache.db tells -- DatabaseConnection::setDeleteTaskLog(). */
  void setDeleteTaskLog( DeleteTaskLog* log ) noexcept;

  /** @brief Starts measuring a delete task on beecache.db -- DatabaseConnection::beginDelete(). */
  [[nodiscard]] DeleteMeasure beginDelete( DeleteTaskLog::Kind kind );

  /** @brief "Always delete data securely" for beecache.db -- DatabaseConnection::setSecureDelete(); kept for open() when called before it. */
  void setSecureDelete( bool on );

  /** @brief Runs a checkpoint reclaimFreedPages() could not finish, once -- DatabaseConnection::settleOwedCheckpoint(). */
  void settleOwedCheckpoint();

  /**
   * @brief Writes a consistent copy of the whole file to target_path, a file that does not exist yet -- DatabaseConnection::snapshotInto().
   * @return True when the whole copy is written; false when closed, target_path exists or the copy failed.
   */
  [[nodiscard]] bool snapshotInto( const QString& target_path );

  /**
   * @brief A voice message's bytes for playback: the vault's, else an archive's.
   * @return Decrypted bytes; a null QByteArray when neither holds content_hash.
   */
  [[nodiscard]] QByteArray loadPlayableVoice( const QByteArray& content_hash );

  // Chat archives

  /** @brief What saveChatArchive() did with one archive. */
  enum class ArchiveSaveOutcome
  {
    Stored,      ///< Written, with its media, in one transaction.
    AlreadyHere, ///< An archive of the same origin folder and title is stored already: nothing written.
    Declined,    ///< Not enough free disk space: nothing written.
    Failed       ///< A write failed: rolled back, nothing written.
  };

  /**
   * @brief Stores one archive, its content and its media, all or nothing.
   *
   * **Idempotent by origin and title**: an archive imported again from the
   * same installation is not stored twice. Each media row is written once,
   * whatever number of archives show it, and referenced by each. Declines,
   * as the vault does, when the disk would fall under
   * `DiskSpace::c_minimumFreeBytes`.
   */
  [[nodiscard]] ArchiveSaveOutcome saveChatArchive( const ChatArchiveImportItem& item );

  /** @return Every archive, without its content, the most recent last entry first, then by title and id: a fixed order. */
  [[nodiscard]] QList<ChatArchive> loadChatArchives();

  /**
   * @brief Moves every archive linked to one user over to another: a private chat that joined another takes its archives along.
   *
   * Only an archive of kind User whose uuid is from_user_uuid; a group's archive bearing the same uuid is not a user's.
   * **Deliberately the uuid rewritten, not a second link kept**: the link stays one uuid, and nothing remembers the
   * user it named before, as nothing remembers the merge itself.
   * @param from_user_uuid The user whose private chat joined another.
   * @param to_user_uuid The user whose private chat it joined.
   * @return How many archives moved; -1 when the database is closed, a uuid null or the update failed.
   */
  [[nodiscard]] int relinkUserChatArchives( const QUuid& from_user_uuid, const QUuid& to_user_uuid );

  /**
   * @param archive_id The archive's id.
   * @param ok Set to false when the archive does not exist or its content cannot be decrypted or read.
   * @return Its decrypted content.
   */
  [[nodiscard]] ChatArchiveContent loadChatArchiveContent( const QUuid& archive_id, bool* ok = nullptr );

  /** @return The thumbnails an archive shows: content hash -> decrypted PNG bytes. */
  [[nodiscard]] QHash<QByteArray, QByteArray> loadChatArchiveThumbnails( const QUuid& archive_id );

  /**
   * @brief Deletes an archive and its references in one transaction, then every media row no archive shows, in batches.
   *
   * **Deliberately batched**: with secureDelete() on, every freed page is
   * zeroed through the WAL, so one statement over the whole archive needed
   * about its size free on the disk -- just when the person deletes to make
   * room. Each batch frees at most c_archiveMediaDeleteBatchBytes and is
   * followed by a checkpoint. A batch that fails leaves its rows for the
   * next archive's delete, which looks for every row no archive shows.
   * @return True once the archive is gone (including a no-op for an unknown id), false on a failure, rolled back.
   */
  [[nodiscard]] bool removeChatArchive( const QUuid& archive_id );

protected:
  /**
   * @brief This file's own currently available disk space, in bytes.
   *
   * A protected virtual seam purely for tests: genuinely simulating a
   * full disk was judged impractical, so a test-local subclass
   * overrides this to drive saveVaultEntry()'s decline
   * path deterministically.
   * @return DiskSpace::availableBytes() for this file's own path; -1 if the file is not open.
   */
  [[nodiscard]] virtual qint64 availableBytesForOwnPath() const;

  /** @brief Test seam: called after each batch of removeChatArchive()'s media is committed, before its checkpoint. */
  virtual void archiveMediaBatchRemoved();

private:
  bool initializeSchema();
  [[nodiscard]] QByteArray loadChatArchiveMedia( const QByteArray& content_hash );
  /** @brief removeChatArchive()'s second half: the media no archive shows, in batches, each followed by a checkpoint while secureDelete() is on. */
  void removeOrphanedChatArchiveMedia();

  /**
   * @brief Reads this file's salt from cache_meta, or mints and stores one for a brand-new file.
   * @param out_salt Set to a valid salt on success.
   * @return False if the meta table can't be read or written, or holds a malformed salt -- open() must refuse the file then.
   */
  bool loadOrCreateEncryptionSalt( QByteArray& out_salt );

  DatabaseConnection m_connection;
  DatabaseCipher m_cipher;
};

#endif // MM_DATABASECACHE_H
