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

#ifndef MM_DATABASEMAIN_H
#define MM_DATABASEMAIN_H

#include "DatabaseCipher.h"
#include "DatabaseConnection.h"
#include "DatabaseHeldOperation.h"
#include "DatabaseInterface.h"
#include <QSqlDatabase>
#include <QVariantList>

#include <functional>
#include <optional>

/**
 * @class DatabaseMain
 * @brief Concrete SQLite storage implementation of DatabaseInterface.
 *
 * Handles native SQLite connections, database file creation, schema initialization (WAL mode),
 * indexed SQL queries, and JSON payload persistence.
 *
 * **Every `payload` column (messages/users/groups) is encrypted at rest**
 * through an owned DatabaseCipher (`m_cipher`), keyed once per open() with
 * the resolved password and this file's own salt (generated once,
 * persisted in `db_meta` -- see loadOrCreateEncryptionSalt()); a fixed
 * per-file salt is what lets the cipher's derived-key cache keep per-row
 * encryption fast. The connection itself is an owned DatabaseConnection
 * (`m_connection`). Both are composed, never inherited. What stays
 * specific to this class: the schema, the canary and password
 * policy (resolvePassword()) and the low-disk-space write deferral.
 */
class DatabaseMain : public DatabaseInterface
{
public:
  /**
   * @brief Constructs the instance and reserves a unique QSqlDatabase connection name.
   */
  DatabaseMain();

  /**
   * @brief Closes the connection, if still open, and releases it.
   */
  ~DatabaseMain() override;

  /**
   * @brief Opens the SQLite file at db_path on the calling thread, initializes its schema, and resolves the encryption password to use.
   * @param db_path Path to the SQLite database file.
   * @param password This installation's real per-installation password (see DatabasePasswordStore). **Never empty**: an empty one opens nothing, not even a new file, and counts as a wrong password (lastOpenFailure()).
   * @return True if the database was opened, its schema verified, and the password confirmed (see lastOpenFailure() for why a false here failed); false otherwise.
   */
  virtual bool open( const QString& db_path, const QByteArray& password ) override;

  /**
   * @brief Reports whether the most recent open() failed specifically because the resolved password didn't match this database's own canary.
   * @return True only right after an open() that failed for that specific reason; false otherwise, including before any open() call.
   */
  [[nodiscard]] virtual DatabaseOpenFailure lastOpenFailure() const override;

  /**
   * @brief Closes the connection and removes it from Qt's connection registry.
   */
  virtual void close() override;
  virtual bool beginWriteBatch() override;
  virtual bool commitWriteBatch() override;
  virtual bool setSynchronousNormal( bool normal ) override;
  virtual qint64 reclaimFreedPages( int max_msecs ) override;
  virtual qint64 reclaimOnePass() override;
  [[nodiscard]] virtual qint64 freePagesLeft() const override;
  virtual bool emptyWal() override;
  [[nodiscard]] virtual qint64 walFileSize() const override;
  virtual void setDeleteTaskLog( DeleteTaskLog* log ) override;
  [[nodiscard]] virtual DeleteMeasure beginDelete( DeleteTaskLog::Kind kind ) override;
  virtual void setSecureDelete( bool on ) override;
  void setLowDiskHoldBounds( int own_max, int per_sender ) override;
  virtual void settleOwedCheckpoint() override;
  virtual bool snapshotInto( const QString& target_path ) override;
  virtual QSet<QByteArray> loadVaultContentHashes() override;
  virtual QSet<QByteArray> loadAttachmentContentHashes() override;

  /**
   * @brief Upserts a message row and its recipients', reactions' and outbox rows in one savepoint -- or defers it in memory if disk space is currently too low.
   * @param message The ChatMessage to persist.
   * @param queued_active_day The active day a recipient row written now starts waiting on.
   * @return See DatabaseInterface::saveChatMessage()'s own doc comment.
   */
  virtual ChatMessageSaveOutcome saveChatMessage( const ChatMessage& message, int queued_active_day = 0 ) override;

  /** @brief See DatabaseInterface::saveChatMessageIfAbsent()'s own doc comment. */
  virtual ChatMessageSaveOutcome saveChatMessageIfAbsent( const ChatMessage& message ) override;

  /**
   * @brief Loads a page of messages for a group by (timestamp, id), returned in chronological order.
   * @param group_id Identifier of the group to query.
   * @param before_message_id ID_INVALID for the newest page; otherwise the page just older than this message.
   * @param limit Maximum number of messages to retrieve.
   * @return Messages ordered chronologically (oldest to newest); empty on error, for a cursor not in this chat, or if the group has none.
   */
  virtual QList<ChatMessage> loadChatMessages( VNumber group_id, VNumber before_message_id = ID_INVALID, int limit = 50 ) override;
  virtual qint64 countChatMessagesBetween( VNumber group_id, VNumber before_message_id, const QUuid& message_uuid ) override;

  virtual QList<ChatMessageReadMark> markChatRead( VNumber group_id, const QDateTime& at ) override;
  virtual QList<ChatMessageReadMark> markMessagesRead( const QList<QUuid>& message_uuids, const QDateTime& at ) override;
  virtual bool setReceiptState( const QUuid& message_uuid, VNumber group_id, VNumber recipient_id, ReceiptState state, const QDateTime& at ) override;
  virtual QList<ChatMessageReceiptUpdate> markReadBy( VNumber group_id, VNumber recipient_id, const QList<QUuid>& message_uuids, const QDateTime& at ) override;
  virtual QList<ChatMessageReceiptUpdate> expireWaitingCopies( int today_active_day, int term_active_days ) override;
  virtual QList<GivenUpOwedAct> expireOwedActs( int today_active_day, int term_active_days ) override;
  virtual bool withdrawRecipients( const QUuid& message_uuid, const VNumberSet& recipient_ids ) override;
  virtual bool setReaction( const QUuid& message_uuid, VNumber reactor_id, const QString& emoji, const QDateTime& at ) override;
  virtual bool removeReaction( const QUuid& message_uuid, VNumber reactor_id ) override;
  virtual bool setReactionPending( const QUuid& message_uuid, const VNumberSet& recipient_ids, bool is_removal, int active_day, bool starts_waiting ) override;
  virtual bool setStarred( const QUuid& message_uuid, bool starred ) override;
  virtual bool setVoicePlayed( const QUuid& message_uuid ) override;
  virtual bool setConvertedVoice( const QUuid& message_uuid, const ChatMessageAttachment& converted ) override;
  virtual bool setCallLength( const QUuid& message_uuid, qint64 msecs ) override;
  virtual bool editMessageText( const QUuid& message_uuid, const QString& text, const QList<ChatMention>& mentions, bool mentions_me, const QDateTime& edited_at, const QDateTime& change_shown_at ) override;
  virtual bool markDeletedForEveryone( const QUuid& message_uuid, const QDateTime& deleted_at, const QDateTime& change_shown_at ) override;
  virtual bool setChangePending( const QUuid& message_uuid, const VNumberSet& recipient_ids, int active_day, bool starts_waiting ) override;
  virtual bool setPollVote( const QUuid& message_uuid, VNumber voter_id, const QList<quint8>& answers, const QDateTime& at ) override;
  virtual bool setPollVotePending( const QUuid& message_uuid, const VNumberSet& recipient_ids, int active_day, bool starts_waiting ) override;
  virtual bool closePoll( const QUuid& message_uuid, const QDateTime& closed_at, const QHash<VNumber, ChatPollVote>& final_votes,
                          const QList<ChatPollElector>& absentees, bool record_known ) override;

  /**
   * @brief Keys cipher for a second, read-only connection to a file a DatabaseMain opened: the file's own salt, and the password its canary accepts.
   *
   * For a reader on another thread (ChatHistorySearch), which keys a
   * cipher of its own rather than sharing this class's. The same rule as
   * open(): an empty password keys nothing. **Never writes**: a file
   * without a valid salt or a canary has not been opened by this class,
   * and is refused.
   * @param reader The open reading connection.
   * @param password The password the file was opened with, as open() takes it.
   * @param cipher Keyed on success; left without a key otherwise.
   * @return True if cipher now decrypts the file's payloads.
   */
  [[nodiscard]] static bool keyReaderCipher( const DatabaseConnection& reader, const QByteArray& password, DatabaseCipher& cipher );

  /** @brief What a file's `min_reader_version` says to this build: readMinimumReader(). */
  enum class MinimumReader
  {
    Readable,   /**< A number this build reaches. */
    Newer,      /**< A number above this build's: a later BeeBEEP wrote the file. */
    NotANumber, /**< A value this build cannot read. */
    NoMetaTable, /**< No db_meta at all: a brand-new file. */
    NotFound,   /**< db_meta without the key: written before the key existed. */
    Error       /**< The connection is closed or a query failed. */
  };

  /**
   * @brief Reads a file's `min_reader_version` from db_meta, through any connection to it, and judges it against this build's reader.
   *
   * The one rule: open() lets in Readable, NoMetaTable and NotFound and
   * refuses the rest as NewerBuild (a value it cannot read was written by a
   * later build, never guessed); a restore, whose copy must be a whole file
   * of ours, lets in only Readable.
   */
  [[nodiscard]] static MinimumReader readMinimumReader( const DatabaseConnection& connection );

  /** @brief How many operations wait in memory for the disk, at most -- see DatabaseMain.cpp; a test reads it to fill the queue. */
  [[nodiscard]] static int maxHeldOperations() noexcept;

  /**
   * @brief Counts, per chat, received messages not yet marked Read, over the unread rows' own index.
   * @return Per-chat unread counts; a chat with none is absent, never present with 0.
   */
  virtual UnreadCounts loadUnreadMessageCounts() override;

  virtual QSet<VNumber> loadChatIdsWithMessages() override;
  virtual QSet<QUuid> loadWrittenHereMessageUuids() override;

  /**
   * @brief Loads, per chat, only the most recent message: one index seek per chat.
   * @return Per-chat most recent ChatMessage; a chat with none is absent.
   */
  virtual QHash<VNumber, ChatMessage> loadLastMessagePerChat() override;
  virtual QHash<VNumber, ChatLastReaction> loadLastReactionPerChat() override;

  /**
   * @brief Looks up whichever of message_uuids this installation has a record of (see DatabaseInterface's own doc comment).
   * @param message_uuids The specific messages to look up.
   * @return Whichever of message_uuids was found, persisted or still-pending.
   */
  virtual QList<ChatMessage> loadChatMessagesByUuids( const QList<QUuid>& message_uuids ) override;

  /**
   * @brief Loads every message this local user sent in group_id that recipient_id has not yet marked Read (see DatabaseInterface's own doc comment).
   * @param group_id Identifier of the chat to scan.
   * @param recipient_id The peer whose own acknowledgment state is being checked.
   * @param limit The most uuids returned.
   * @return Every matching message, chronologically ascending; empty on error or if none.
   */
  virtual QList<QUuid> loadOwnMessageUuidsAwaitingReadBy( VNumber group_id, VNumber recipient_id, int limit ) override;
  virtual QList<QUuid> loadReadMessageUuids( const QList<QUuid>& message_uuids, const QUuid& asker_uuid = QUuid() ) override;
  virtual bool wasDeletedHere( const QUuid& message_uuid, const QList<QUuid>& possible_senders ) override;
  virtual int expireDeletedMessageMarks( int today_active_day, int term_active_days ) override;

  /**
   * @brief Loads every locally-sent message with a recipient still Pending or Sent, and every message with a reaction still to deliver (see DatabaseInterface's own doc comment).
   * @return Every matching message, chronologically ascending; empty on error or if none.
   */
  virtual QList<ChatMessage> loadUndeliveredOutgoingChatMessages() override;

  /**
   * @brief Deletes a chat message row outright, by its own messageUuid(); its child rows go by `ON DELETE CASCADE`.
   * @param message_uuid The message to remove.
   * @param active_day Today's active day, what the deleted message's mark is kept from; 0 lets the next sweep stamp it.
   * @return True if the delete statement executed successfully (including if no row matched), false otherwise.
   */
  virtual bool removeChatMessage( const QUuid& message_uuid, int active_day = 0 ) override;
  virtual QList<QUuid> removeChatMessages( VNumber chat_id, bool* ok, int active_day = 0 ) override;
  virtual MessageRetentionBatch judgeDueMessages( const MessageRetentionSweep& sweep, const MessageRetentionCursor& from, int max_messages ) override;
  virtual MessageRetentionBatch deleteDueMessages( const MessageRetentionSweep& sweep, const MessageRetentionCursor& from, int max_messages ) override;
  virtual int moveChatMessages( VNumber from_chat_id, VNumber to_chat_id, bool* ok ) override;

  /**
   * @brief Queries the highest user id currently stored.
   * @return The maximum id found in the users table, or ID_START (never 0/ID_INVALID) if empty or on error.
   */
  virtual VNumber maxUserId() override;

  /**
   * @brief Inserts or replaces a user row (upserted by id), serializing the persisted subset of User to JSON.
   * @param user The User to persist; must already carry a valid id.
   * @return True if the row was written successfully, false otherwise.
   */
  virtual bool saveUser( const User& user ) override;

  /**
   * @brief Loads every persisted remote User.
   * @return Every row currently in the users table, in no particular order; empty on error.
   */
  virtual QList<User> loadUsers() override;

  /**
   * @brief Deletes a remote user row outright, by id.
   * @param user_id The user to remove.
   * @return True if the delete statement executed successfully (including if no row matched -- a delete of an already-absent id is not an error), false otherwise.
   */
  virtual bool removeUser( VNumber user_id ) override;

  /**
   * @brief Queries the highest group id currently stored.
   * @return The maximum id found in the groups table, or ID_START (never 0/ID_INVALID) if empty or on error.
   */
  virtual VNumber maxGroupId() override;

  /**
   * @brief Inserts or replaces a group row (upserted by id), serializing the persisted subset of Group to JSON.
   * @param group The Group to persist; must already carry a valid id.
   * @return True if the row was written successfully, false otherwise.
   */
  virtual bool saveGroup( const Group& group ) override;

  /**
   * @brief Loads every persisted CustomGroup.
   * @return Every row currently in the groups table, in no particular order; empty on error.
   */
  virtual QList<Group> loadGroups() override;

  /**
   * @brief Inserts or replaces a file_transfers row (see DatabaseInterface's own doc comment).
   * @param record The FileTransferRecord to persist.
   * @return True if the row was written successfully, false otherwise.
   */
  virtual bool saveFileTransfer( const FileTransferRecord& record ) override;

  /**
   * @brief Updates only the `state` column of an existing file_transfers row (see DatabaseInterface's own doc comment).
   */
  virtual bool updateFileTransferState( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, FileTransferState state, FileTransferHold held_by = FileTransferHold::None ) override;
  virtual bool updateFileTransferRejectReason( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction,
                                               FileTransferControlPayload::Reason reason ) override;

  /**
   * @brief Updates only the `bytes_checkpoint` column of an existing file_transfers row (see DatabaseInterface's own doc comment).
   */
  virtual bool updateFileTransferCheckpoint( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, FileSizeType bytes_checkpoint ) override;

  /**
   * @brief Loads one transfer's own record by its composite key.
   * @param message_id The announcing ChatMessage's own messageUuid().
   * @param peer_uuid The other party in this specific transfer.
   * @param direction Which side of the transfer this installation is on.
   * @return The matching record; a default-constructed one (state() == FileTransferState::None) if none matches or on error.
   */
  virtual FileTransferRecord loadFileTransfer( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction ) override;

  /**
   * @brief Loads every transfer record still in Requesting, Transferring, or Paused state.
   * @return Every matching record, in no particular order; empty on error or if none.
   */
  virtual QList<FileTransferRecord> loadActiveFileTransfers() override;
  virtual QList<FileTransferRecord> loadFileTransfersByMessageId( const QUuid& message_id ) override;
  virtual QList<FileTransferRecord> loadFileTransfersOfChat( VNumber chat_id ) override;
  virtual QList<FileTransferRecord> loadCompletedDownloadsFrom( const QUuid& peer_uuid, int max_age_days ) override;
  virtual QList<FileTransferRecord> loadPendingIncomingFileOffers() override;
  virtual bool stampUnstampedOfferedFileTransfers( int today_active_day ) override;
  virtual QList<FileTransferRecord> loadExpiredOfferedFileTransfers( int today_active_day, int ttl_active_days ) override;
  virtual bool hasAnyFileTransferReferencingContentHash( const QByteArray& content_hash ) override;
  virtual QByteArray settledCreatedCopyHash( const QUuid& message_id, const QList<QUuid>& settled_peer_uuids ) override;

  /**
   * @brief Looks up a Completed transfer record sharing an exact content hash.
   * @param content_hash The SHA-256 digest to look for.
   * @param sender_uuid The offering peer's privateUuid(); a null uuid looks at every sender's rows.
   * @return A matching Completed record; a default-constructed one (state() == FileTransferState::None) if none is found or on error.
   */
  virtual FileTransferRecord findCompletedFileTransferByContentHash( const QByteArray& content_hash, const QUuid& sender_uuid ) override;
  virtual QList<FileTransferRecord> findUnfinishedSendFileTransfersInChatByContentHash( const QByteArray& content_hash, VNumber chat_id ) override;

  /**
   * @brief Deletes a transfer record outright, by its composite key.
   * @param message_id The announcing ChatMessage's own messageUuid().
   * @param peer_uuid The other party in this specific transfer.
   * @param direction Which side of the transfer this installation is on.
   * @return True if the delete statement executed successfully (including if no row matched), false otherwise.
   */
  virtual bool removeFileTransfer( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction ) override;

  /**
   * @brief Inserts or updates a known_addresses row (upserted by userUuid + host + port), then prunes that peer's rows.
   * @param known_address The KnownAddress to persist.
   * @param retention The rules the peer's rows are judged by after the write.
   * @param now The present time the rules' age is measured from.
   * @return True if the row was written successfully, false otherwise.
   */
  virtual bool saveKnownAddress( const KnownAddress& known_address, const KnownAddressRetention& retention, const QDateTime& now ) override;

  /**
   * @brief Judges every known_addresses row by retention and deletes or merges what it says.
   * @param retention The rules.
   * @param now The present time the rules' age is measured from.
   * @return The number of rows deleted; -1 on error.
   */
  virtual int pruneKnownAddresses( const KnownAddressRetention& retention, const QDateTime& now ) override;

  /** @brief See DatabaseInterface::deleteKnownAddresses(). */
  virtual bool deleteKnownAddresses( const QList<KnownAddress>& rows ) override;

  /**
   * @brief Loads every persisted known_addresses row.
   * @return Every row currently in the known_addresses table, in no particular order; empty on error.
   */
  virtual QList<KnownAddress> loadKnownAddresses() override;

  /**
   * @brief Inserts or replaces a blocked_users row (upserted by userUuid).
   * @param blocked_user The BlockedUser to persist.
   * @return True if the row was written successfully, false otherwise.
   */
  virtual bool saveBlockedUser( const BlockedUser& blocked_user ) override;

  /**
   * @brief Deletes a blocked_users row by its userUuid.
   * @param user_uuid The peer to unblock.
   * @return True if the delete statement executed successfully (including if no row matched), false otherwise.
   */
  virtual bool removeBlockedUser( const QUuid& user_uuid ) override;

  /**
   * @brief Loads every persisted blocked_users row.
   * @return Every row currently in the blocked_users table, in no particular order; empty on error.
   */
  virtual QList<BlockedUser> loadBlockedUsers() override;

  /**
   * @brief Inserts or replaces a group_acceptances row (upserted by groupUuid), its content encrypted.
   * @return True if the row was written successfully, false otherwise.
   */
  virtual bool saveGroupAcceptance( const GroupAcceptance& acceptance ) override;

  /**
   * @brief Deletes a group_acceptances row by its group uuid.
   * @return True if the statement executed (a missing row included), false otherwise.
   */
  virtual bool removeGroupAcceptance( const QUuid& group_uuid ) override;

  /**
   * @brief Loads every readable group_acceptances row.
   * @return See DatabaseInterface's own doc comment.
   */
  virtual QList<GroupAcceptance> loadGroupAcceptances() override;

  virtual bool savePluginOutboxEntry( const PluginOutboxEntry& entry ) override;
  virtual bool removePluginOutboxEntry( const QUuid& session_uuid, const QUuid& recipient_uuid, quint32 sequence ) override;
  virtual QList<PluginOutboxEntry> loadPluginOutbox() override;
  virtual bool savePluginSession( const PluginSession& session ) override;
  virtual bool removePluginSession( const QUuid& session_uuid ) override;
  virtual QList<PluginSession> loadPluginSessions() override;
  virtual bool saveChatDraft( const ChatDraft& draft ) override;
  virtual bool deleteChatDraft( VNumber chat_id ) override;
  virtual QList<ChatDraft> loadChatDrafts() override;
  virtual bool savePresetMessage( const PresetMessage& preset, int position ) override;
  virtual bool removePresetMessage( VNumber id ) override;
  virtual bool savePresetMessageOrder( const QList<VNumber>& ids ) override;
  virtual QList<PresetMessage> loadPresetMessages() override;

  /**
   * @brief Re-checks disk-space availability and, if no longer degraded, writes out everything deferred while it was.
   * @return See DatabaseInterface's own doc comment.
   */
  virtual DatabaseFlushResult reevaluateDiskSpaceAndFlushPendingWrites() override;

  /**
   * @brief Reports whether writes are currently being deferred for lack of disk space.
   */
  [[nodiscard]] virtual bool isWriteDegraded() const override;

protected:
  /**
   * @brief Reports currently available bytes on this database's own filesystem.
   *
   * A protected virtual seam purely for tests: a test-local subclass
   * overrides this to return a controlled value, since genuinely simulating
   * a full disk in an automated test was judged impractical. Never
   * overridden in production code.
   * @return DiskSpace::availableBytes() for this file's own path; -1 if the file is not open.
   */
  [[nodiscard]] virtual qint64 availableBytesForOwnPath() const;

  /**
   * @brief Commits db's open transaction -- what commitWriteBatch() calls before deciding.
   *
   * The same kind of test-only seam as availableBytesForOwnPath(): a test
   * subclass returns false to see a failed commit rolled back and every
   * write of the batch answered as not durable. Never overridden in
   * production code.
   * @return True when the transaction is committed.
   */
  [[nodiscard]] virtual bool commitTransaction( QSqlDatabase& db );

private:
  /**
   * @brief Creates every table but the messages family (users, groups, db_meta, file transfers, addresses, ...) and their indexes, if not already present.
   * @return True if the schema is ready for use, false otherwise.
   */
  bool initializeSchema();

  /**
   * @brief Creates the messages family -- messages, message_receipts, message_reactions and the three owed-act outboxes -- in its current shape, and the schema version.
   *
   * **An older `messages` (no `sender_id`) is dropped and created again,
   * empty**, with every file_transfers row (each one an attachment of a
   * dropped message), in one savepoint with the version: before 6.0.0 no
   * release's data has to survive, and the users, groups, keys and
   * addresses are left as they are. Run after resolvePassword(): a wrong
   * password must not drop anything.
   * @return True if the family is ready for use.
   */
  bool initializeMessageSchema();

  /**
   * @brief Reads this file's salt from db_meta, or mints and stores one for a brand-new file.
   * @param out_salt Set to a valid salt on success.
   * @return False if db_meta can't be read or written, or holds a malformed salt -- open() must refuse the file then.
   */
  bool loadOrCreateEncryptionSalt( QByteArray& out_salt );

  /**
   * @brief Refuses a file whose `min_reader_version` in db_meta is above this build's, or not a number.
   *
   * Run on the read-only connection of judgeBeforeWriting(), then again
   * right after the writing connection opens: a newer build's file is left
   * exactly as it was, and lastOpenFailure() says NewerBuild.
   * @param connection The connection to read db_meta through.
   * @return True to go on (no db_meta yet, no key, or a reader this build is).
   */
  [[nodiscard]] bool checkMinimumReader( const DatabaseConnection& connection );

  /**
   * @brief Judges an existing file through a read-only connection of its own before the writing one opens.
   *
   * **Deliberately before a byte is written**: the writing open sets the
   * journal and the vacuum mode, and the schema follows -- on a file a
   * newer build wrote, or one under another password, none of it may
   * happen. Read here: the minimum reader, the salt, the canary, each as
   * open() would (the cipher keyed by a right password, so it is derived
   * once). A file with no salt or no canary yet is a first open that did
   * not finish: nothing to judge, the writing open goes on as before.
   * @param db_path The file open() was given.
   * @param password The candidate password, never empty.
   * @return False with lastOpenFailure() set: NewerBuild, WrongPassword, or CannotOpen.
   */
  [[nodiscard]] bool judgeBeforeWriting( const QString& db_path, const QByteArray& password );

  /** @brief Whether db_meta exists, read through connection; false when it cannot be read either. */
  [[nodiscard]] static bool metaTableExists( const DatabaseConnection& connection );

  /**
   * @brief Judges a stored canary: a newer build's format, or the password's -- keying m_cipher when it is right.
   * @return False with lastOpenFailure() NewerBuild or WrongPassword.
   */
  [[nodiscard]] bool judgeCanary( const QByteArray& stored_canary, const QByteArray& password, const QByteArray& salt );

  /** @brief Writes this build's reader version as the file's `min_reader_version` when the key is absent; never lowers one. */
  [[nodiscard]] bool writeMinimumReaderIfAbsent();

  /**
   * @brief Decides which password this open() actually uses, keys m_cipher accordingly, and updates the persisted canary if needed.
   *
   * Two cases:
   *  1. A canary already exists in `db_meta` -- candidate_password must
   *     decrypt it to the fixed expected plaintext, or this is a genuine
   *     wrong-password case (`lastOpenFailure()` becomes WrongPassword,
   *     this returns false, nothing else about the database is touched).
   *  2. No canary -- a brand-new database. Adopts candidate_password as
   *     the key and writes the first canary.
   *
   * **Keys m_cipher before checking the canary** (case 1), not a temporary
   * cipher: the derived key is then already cached for every row read or
   * written afterwards, exactly as before DatabaseCipher existed. A canary
   * that can't be read at all is treated as absent, as it always was.
   * @param candidate_password The password this open() call was given, never empty.
   * @param salt This file's own salt, from loadOrCreateEncryptionSalt().
   * @return True unless case 1 detected a real mismatch.
   */
  bool resolvePassword( const QByteArray& candidate_password, const QByteArray& salt );

  /**
   * @brief Makes a canary under the current key and persists it in `db_meta` (replacing any existing one).
   * @return True if the row was written successfully.
   */
  bool writeCanary();

  /**
   * @brief Encrypts a JSON payload for storage under the current key.
   * @param plaintext_json Compact JSON bytes, as produced by e.g. `QJsonDocument::toJson( QJsonDocument::Compact )`.
   * @param context The value's place: its table, column and row.
   * @return The encrypted blob to bind into a `payload` column; empty on failure.
   */
  [[nodiscard]] QByteArray encryptPayload( const QByteArray& plaintext_json, const DatabaseSealContext& context ) const;

  /**
   * @brief Decrypts a `payload` column's blob and parses it as JSON.
   *
   * A decryption failure (wrong password, corrupted row, or data written
   * before this feature existed) returns a non-object `QJsonDocument`,
   * which every existing call site's own `if( json_doc.isObject() )` guard
   * already treats as "skip this row" -- the same tolerance already given
   * to garbage/malformed JSON, no new branch needed at any call site.
   * @param encrypted_blob Raw bytes read back from a `payload` column.
   * @param context The place it was read from, built as the writer built it; another place fails as a wrong password does.
   * @return The decoded JSON document; a non-object document on any failure.
   */
  [[nodiscard]] QJsonDocument decryptPayloadToJson( const QByteArray& encrypted_blob, const DatabaseSealContext& context ) const;

  /**
   * @brief Re-evaluates the current degraded/normal write tier against availableBytesForOwnPath(), with hysteresis.
   *
   * The single source of truth both an individual save (called every time,
   * a cheap stat()-class check) and the periodic sweep (see
   * reevaluateDiskSpaceAndFlushPendingWrites()) consult -- so the two never
   * disagree about the current tier. Uses a higher threshold to leave
   * degraded mode than to enter it (see the two constants in
   * DatabaseMain.cpp's own anonymous namespace), so a value oscillating
   * right at one boundary can't flip the tier back and forth on every
   * check. Fails open (never degraded) if availableBytesForOwnPath()
   * can't determine a real number -- same DiskSpace philosophy already
   * established elsewhere.
   * @return The (possibly just-updated) m_dbWritesDegraded.
   */
  bool updateDegradedTierAndCheck();

  /**
   * @brief Inserts message_id into m_pendingChatMessages/m_pendingChatMessageOrder, first evicting what a bound asks: the user's own past m_lowDiskHoldOwnMax, a sender's past m_lowDiskHoldPerSender, the incoming past c_maxPendingChatMessages (the largest holder's oldest). Evictions are left in m_lastEvictedFromHold.
   *
   * A re-queue of an already-pending uuid replaces its stored ChatMessage
   * in place and does not move its position in the eviction order -- it
   * is logically the same still-unsaved message, not a new arrival.
   */
  void enqueuePendingChatMessage( const ChatMessage& message );

  /** @brief The actual write of a message and its child rows, in one savepoint, shared by the normal write path and the flush path. */
  ChatMessageSaveOutcome rawSaveChatMessage( const ChatMessage& message, int queued_active_day );

  /**
   * @brief Writes the recipients', reactions' and outbox rows of one stored message: the half of rawSaveChatMessage() after the row itself.
   * @return False when a statement failed (the caller's savepoint then rolls everything back).
   */
  bool saveChatMessageChildRows( QSqlDatabase& db, VNumber message_id, const ChatMessage& message, int queued_active_day );

  /**
   * @brief Runs a prepared query whose columns are the message columns (see DatabaseMain.cpp) and builds a whole ChatMessage per row, child rows included.
   * @param query A prepared, bound query not yet executed.
   * @param what What the query reads, for the log line of a failure.
   * @return The messages in the query's own order; empty on error.
   */
  QList<ChatMessage> readChatMessages( QSqlQuery& query, const char* what ) const;

  /** @brief Adds to each message its recipients', reactions' and outbox rows, read for the whole list at once (three queries, not three per message). */
  void attachChildRows( QList<ChatMessage>& messages ) const;

  /**
   * @brief Carries out one change to a stored message -- or holds it, in order, while writes are held.
   *
   * **A message itself still held in memory is changed in place**
   * (patchHeldMessage()), never through SQL: its row does not exist yet.
   * Otherwise the operation runs now (applyOperation()), or, while the disk
   * is too full, joins m_heldOperations (the oldest dropped past
   * c_maxHeldOperations, logged: a state on disk may be lost, never a
   * message), replayed by the next successful flush after the held
   * messages.
   * @return False on a genuine failure of the statement; true when it ran, was held, or patched a held message.
   */
  bool runOperation( const DatabaseHeldOperation& operation );

  /** @brief Applies operation to the held copies of the messages it names; returns the uuids it did not find held, for SQL. */
  [[nodiscard]] QList<QUuid> patchHeldMessages( const DatabaseHeldOperation& operation );

  /** @brief The SQL of one operation, run now; false on a genuine failure. */
  bool applyOperation( const DatabaseHeldOperation& operation );

  /**
   * @brief Opens a stored message's content, changes it, and writes it back encrypted -- the one way an operation changes what a sender wrote.
   * @param db The open connection.
   * @param message_id The row.
   * @param encrypted_payload The row's payload as read.
   * @param change What to change on the content (only the fields of ChatMessage::toJsonObject() are written back).
   * @param extra_assignments More `, column = ?` assignments for the same UPDATE, empty for none.
   * @param extra_values Their values, in order.
   * @return False on a genuine failure; true also for a row this key cannot read, left as it is.
   */
  bool rewriteMessageContent( QSqlDatabase& db, VNumber message_id, const QByteArray& encrypted_payload, const std::function<void( ChatMessage& )>& change,
                              const QString& extra_assignments, const QVariantList& extra_values );

  /** A message about to go, for its mark: who sent it, whether it was read. */
  struct DeletedMessage
  {
    QUuid messageUuid;
    VNumber senderId{ ID_INVALID };
    bool wasRead{ false };
  };

  /**
   * @brief Writes the mark of each received message named, inside the caller's own transaction.
   * @return False when one failed: the caller undoes the deletion too.
   */
  [[nodiscard]] bool markDeletedMessages( const QList<DeletedMessage>& deleted_messages, int active_day );

  /** @brief Every chat with a stored message, by id. */
  [[nodiscard]] QList<VNumber> storedChatIds( bool* ok ) const;

  /**
   * @brief Opens a due message's payload for what only it says: an invitation still open, a poll still open.
   * @return False when it cannot be opened: the message is then kept.
   */
  [[nodiscard]] bool readPendingKinds( const QByteArray& payload, const DatabaseSealContext& context, VNumber message_id, VNumber chat_id, qint64 now_msecs, MessageRetention::Facts& facts ) const;

  /** @brief True when the local user answered the invitation in this chat, after the message that carried it. */
  [[nodiscard]] bool isInvitationAnswered( VNumber chat_id, VNumber invitation_message_id, const QUuid& invitation_id ) const;

  /** @brief The uuid of a user, from its held copy or its row; a null one when there is neither. */
  [[nodiscard]] QUuid storedUserUuid( VNumber user_id ) const;

  /** @brief The summary of each own message named (with the recipient whose copy changed), from its recipients' rows or its held copy -- what a change of state is announced with. */
  [[nodiscard]] QList<ChatMessageReceiptUpdate> summariesOf( const QList<std::pair<QUuid, VNumber>>& changed ) const;

  /** @brief Reads which of message_uuids are received, unread and stored -- the answer half of markChatRead()/markMessagesRead(). */
  [[nodiscard]] QList<ChatMessageReadMark> readUnreadMarks( const QList<QUuid>& message_uuids ) const;

  /** @brief The actual `users` INSERT OR REPLACE, shared by the normal write path and the flush path. */
  bool rawSaveUser( const User& user );

  /** @brief The actual `groups` INSERT OR REPLACE, shared by the normal write path and the flush path. */
  bool rawSaveGroup( const Group& group );

  /** @brief The actual `chat_drafts` INSERT OR REPLACE, shared by the normal write path and the flush path. */
  bool rawSaveChatDraft( const ChatDraft& draft );

  /** @brief The actual `preset_messages` INSERT OR REPLACE, shared by the normal write path and the flush path. */
  bool rawSavePresetMessage( const PresetMessage& preset, int position );

  /** @brief The actual `preset_messages` position rewrite under one savepoint, shared by the normal write path and the flush path. */
  bool rawSavePresetMessageOrder( const QList<VNumber>& ids );

  /** The connection to this database file -- see DatabaseConnection. */
  DatabaseConnection m_connection;

  /** At-rest encryption for every payload column, keyed by resolvePassword() -- see DatabaseCipher. */
  DatabaseCipher m_cipher;

  /** `PRAGMA synchronous` as the database opened with it, read the first time setSynchronousNormal() changes it; -1 while it never has. */
  int m_openedSynchronous = -1;

  /** Why the last open() failed -- see lastOpenFailure(). Set at the start of every open() call, None once it succeeded. */
  DatabaseOpenFailure m_lastOpenFailure = DatabaseOpenFailure::None;

  /** True while writes are being deferred in memory rather than persisted -- see updateDegradedTierAndCheck(). Reset on close(), same "in-memory, reopen-losable by design" shape as Core's own m_pendingDeliveryAcks/m_inbox. */
  bool m_dbWritesDegraded = false;

  /** Chat messages accepted but not yet durably saved, keyed by messageUuid() for in-place dedup on a re-update. */
  QHash<QUuid, ChatMessage> m_pendingChatMessages;

  /** m_pendingChatMessages' own FIFO order: eviction, and the order a flush writes them in -- a re-update does not move its entry. */
  QList<QUuid> m_pendingChatMessageOrder;
  int m_lowDiskHoldOwnMax{ 5000 };     ///< setLowDiskHoldBounds(): the user's own messages held at most.
  int m_lowDiskHoldPerSender{ 50 };    ///< ...and each sender's.
  QList<QUuid> m_lastEvictedFromHold;  ///< What the last enqueuePendingChatMessage() pushed out, for its save's outcome.
  bool m_lastOwnEvictedFromHold{ false };

  /** Changes to stored messages accepted while writes are held, in the order they came -- see runOperation(). */
  QList<DatabaseHeldOperation> m_heldOperations;

  /** Users accepted but not yet durably saved, keyed by id -- unbounded: this installation's own known-peer count already bounds it, no cap needed. */
  QHash<VNumber, User> m_pendingUsers;

  /** Groups accepted but not yet durably saved, keyed by id -- same unbounded reasoning as m_pendingUsers. */
  QHash<VNumber, Group> m_pendingGroups;

  /** Chat drafts accepted but not yet durably saved, keyed by chat id -- one per chat at most, so bounded like m_pendingGroups. */
  QHash<VNumber, ChatDraft> m_pendingChatDrafts;

  /** Preset messages accepted but not yet durably saved, keyed by id, each with its position -- at most TextRules::c_maxPresetMessages, so bounded like the drafts. */
  QHash<VNumber, std::pair<PresetMessage, int>> m_pendingPresetMessages;

  /** The latest order of the preset messages asked for while writes were held; written after m_pendingPresetMessages. */
  std::optional<QList<VNumber>> m_pendingPresetMessageOrder;
};

#endif // MM_DATABASEMAIN_H
