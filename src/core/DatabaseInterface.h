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

#ifndef MM_DATABASEINTERFACE_H
#define MM_DATABASEINTERFACE_H

#include <QByteArray>
#include <QString>
#include <QList>
#include <QMetaType>
#include <QSet>
#include <QUuid>
#include <memory>
#include "ChatLastReaction.h"
#include "DeleteMeasure.h"
#include "DeleteTaskLog.h"
#include "ChatMessage.h"
#include "ChatMessageReadMark.h"
#include "ChatMessageReceiptUpdate.h"
#include "ChatMessageSaveOutcome.h"
#include "DatabaseFlushResult.h"
#include "MessageRetentionBatch.h"
#include "MessageRetentionSweep.h"
#include "DatabaseOpenFailure.h"
#include "FileTransferRecord.h"
#include "GivenUpOwedAct.h"
#include "Group.h"
#include "GroupAcceptance.h"
#include "PluginOutboxEntry.h"
#include "PluginSession.h"
#include "PresetMessage.h"
#include "BlockedUser.h"
#include "ChatDraft.h"
#include "KnownAddress.h"
#include "KnownAddressRetention.h"
#include "UnreadCounts.h"
#include "User.h"


/**
 * @class DatabaseInterface
 * @brief Abstract interface defining raw storage operations for persistence backends.
 *
 * This class serves as the contract for concrete storage strategies (e.g., SQLite, NoSQL, or Mock implementations).
 * It remains completely agnostic of low-level driver details, SQL queries, or indexing mechanisms.
 */
class DatabaseInterface
{
public:
  virtual ~DatabaseInterface() = default;

  /**
   * @brief Opens or initializes the underlying storage engine at the specified path.
   * @param db_path The file system path or connection string for the database.
   * @param password Encryption password for backends that encrypt at rest (see DatabaseMain); never empty for a backend that encrypts (DatabaseMain refuses an empty one); a backend with nothing to encrypt (a future non-SQLite implementation) is free to ignore it entirely.
   * @return True if the storage engine opened and verified successfully, false otherwise.
   */
  virtual bool open( const QString& db_path, const QByteArray& password ) = 0;

  /**
   * @brief Why the most recent open() failed: a wrong password, a file written by a newer build, or anything else.
   * @return Meaningful only right after an open() that returned false; CannotOpen by default, for a backend with nothing finer to say -- see DatabaseMain's own override.
   */
  [[nodiscard]] virtual DatabaseOpenFailure lastOpenFailure() const { return DatabaseOpenFailure::CannotOpen; }

  /**
   * @brief Closes the storage engine and releases all associated resources.
   */
  virtual void close() = 0;

  /**
   * @brief Opens one transaction around the writes that follow, until commitWriteBatch().
   *
   * The database thread's drain of its queued writes (DatabaseTaskRunner)
   * is the only caller: one commit, one fsync, for every write of the
   * drain. A write that needs several statements to be whole nests in it
   * by its own savepoint, never by a transaction of its own.
   * @return False when no transaction could be opened (a closed database): the writes then commit one by one.
   */
  virtual bool beginWriteBatch() = 0;

  /**
   * @brief Commits the transaction beginWriteBatch() opened; on failure rolls it back.
   * @return True when every write since beginWriteBatch() is durable; false when none is.
   */
  virtual bool commitWriteBatch() = 0;

  /**
   * @brief Sets `synchronous` to NORMAL, or back to what the database opened with -- a measurement's switch (a Debug build's only, refused before it gets here).
   * @return False on a genuine failure.
   */
  virtual bool setSynchronousNormal( bool normal ) = 0;

  /**
   * @brief Gives the pages a delete freed back to the file system, in bounded passes, for at most max_msecs (0: one pass).
   *
   * Run by the task that deleted (a message's rows, with its cascade) and
   * once at a close the person asked for, never at a system's end; what
   * one pass leaves, above a threshold, is given back by passes of their
   * own the database thread queues after it (DatabaseTaskRunner): the
   * file keeps every freed page otherwise, since incremental auto-vacuum
   * only makes them reclaimable.
   * @return The pages still on the freelist afterwards, -1 on failure.
   */
  virtual qint64 reclaimFreedPages( int max_msecs ) = 0;

  /** @brief One pass of giving freed pages back, with no checkpoint (DatabaseConnection::reclaimOnePass()): the passes the database thread runs after a big delete. */
  virtual qint64 reclaimOnePass() = 0;

  /** @brief The pages on the freelist as last read, no statement (DatabaseConnection::freePagesLeft()). */
  [[nodiscard]] virtual qint64 freePagesLeft() const = 0;

  /** @brief `wal_checkpoint(TRUNCATE)` now, whatever the switch (DatabaseConnection::emptyWal()); true when the WAL was emptied. */
  virtual bool emptyWal() = 0;

  /** @brief The WAL's size on disk now (DatabaseConnection::walFileSize()). */
  [[nodiscard]] virtual qint64 walFileSize() const = 0;

  /** @brief The log every delete measured on beebeep.db tells (DatabaseConnection::setDeleteTaskLog()); set by the database thread's runner. */
  virtual void setDeleteTaskLog( DeleteTaskLog* log ) = 0;

  /** @brief Starts measuring a delete task on beebeep.db (DatabaseConnection::beginDelete()): DeleteMeasure::finish() then takes reclaimFreedPages( 0 )'s place. */
  [[nodiscard]] virtual DeleteMeasure beginDelete( DeleteTaskLog::Kind kind ) = 0;

  /** @brief "Always delete data securely": SQLite's `secure_delete`, and the WAL emptied by every reclaimFreedPages() (DatabaseConnection::setSecureDelete()); kept for open() when called before it. */
  virtual void setSecureDelete( bool on ) = 0;

  /**
   * @brief The low-disk hold's bounds: the user's own messages held at most own_max (past it their oldest goes, said),
   *        and each sender's at most per_sender (past it that sender's oldest goes, never anyone else's).
   */
  virtual void setLowDiskHoldBounds( int own_max, int per_sender ) = 0;

  /** @brief Runs a checkpoint reclaimFreedPages() could not finish, once; a no-op when none is owed (DatabaseConnection::settleOwedCheckpoint()). */
  virtual void settleOwedCheckpoint() = 0;

  /**
   * @brief Writes a consistent copy of the whole database to target_path, a file that does not exist yet (DatabaseConnection::snapshotInto()): the backup's copy.
   *
   * Run outside any write batch: the task runner drains its lane first.
   * @return True when the whole copy is written.
   */
  virtual bool snapshotInto( const QString& target_path ) = 0;

  /**
   * @brief The content hashes every transfer row of a kind BeeBEEP made names (`vault_kind <> 0`), in any state -- what the vault's start sweep keeps.
   */
  virtual QSet<QByteArray> loadVaultContentHashes() = 0;

  /**
   * @brief The content hashes every transfer row but a voice note's names (a person's own file or a picture BeeBEEP made), in any state -- what the attachment thumbnails' start sweep keeps.
   */
  virtual QSet<QByteArray> loadAttachmentContentHashes() = 0;

  /**
   * @brief Persists a ChatMessage into storage, upserted by its own messageUuid() -- or defers it in memory if disk space is currently too low.
   *
   * Returns a ChatMessageSaveOutcome rather than a bare VNumber -- the
   * caller (see Core::onChatMessageSaved()) needs to tell apart three
   * outcomes: a real row id (success), ID_INVALID with deferred == false
   * (a genuine failure -- closed database, encryption failure), and
   * ID_INVALID with deferred == true (space is currently too low; the
   * message is queued in memory and will be retried by
   * reevaluateDiskSpaceAndFlushPendingWrites()). The third is not a
   * failure: a deferred message must still be shown to the local user
   * (see ChatMessage::isTemporary()) and must never be acknowledged to
   * whoever sent it until it is truly durable.
   *
   * **The message's state is stored outside its encrypted content**: the
   * sender, the time (milliseconds since the epoch, UTC), the local
   * user's own delivery and read of a received message, the star and the
   * voice-played flag in columns; one row per recipient of an own message,
   * one per reaction, one per recipient a local reaction (or its removal)
   * still has to reach, in tables of their own -- all written together or
   * not at all. A recipient row already stored keeps the active day it
   * started waiting on.
   * @param message The ChatMessage object to be saved (its own id() field is ignored -- the row's real id is this call's own responsibility).
   * @param queued_active_day The active day (ActiveDayCalendar::today()) a recipient row written now starts waiting on; 0 lets the next sweep stamp it with its own today.
   * @return See ChatMessageSaveOutcome's own doc comment.
   */
  virtual ChatMessageSaveOutcome saveChatMessage( const ChatMessage& message, int queued_active_day = 0 ) = 0;

  /**
   * @brief Like saveChatMessage(), but leaves an already-stored (or still-deferred) row for this messageUuid() untouched, reporting it via ChatMessageSaveOutcome::alreadyExisted.
   *
   * The save path for a message *received from the wire*
   * (Core::onChatMessageReceived()), whose copy is exactly what the sender
   * put on the wire and nothing more. A sender retries a message it never
   * got a DeliveryAck for, so the same ChatMessage can legitimately arrive
   * twice -- and a plain upsert would overwrite the whole persisted
   * JSON with that bare wire copy, wiping every local-only fact
   * accumulated since the first arrival: the local Read state, the
   * personal star, and every reaction. The row this installation already
   * holds is always at least as rich as a retry, so "insert if absent,
   * else keep" is the right rule; every other save (an own message, a
   * receipt, a reaction, a star) keeps using the upsert, since those
   * callers hold the freshest copy.
   *
   * **A message deleted here is not stored again**: its mark (see
   * removeChatMessage()) answers ChatMessageSaveOutcome::deletedHere.
   * @param message The freshly-decoded incoming ChatMessage.
   * @return As saveChatMessage(), plus alreadyExisted and deletedHere -- see ChatMessageSaveOutcome.
   */
  virtual ChatMessageSaveOutcome saveChatMessageIfAbsent( const ChatMessage& message ) = 0;

  /**
   * @brief Loads a page of historical messages for a given group (a private chat, a custom group, or the default group).
   *
   * **Paged by the messages' own order, time then id** (keyset
   * pagination): a message placed back in time after it was written
   * (SmartChatMessagePlacement) has a higher id than its neighbours, so a
   * cursor on the id alone could skip it for ever.
   * @param group_id The unique identifier of the group.
   * @param before_message_id ID_INVALID for the newest page; otherwise the messages just older than this one, by its time then its id. A cursor that is not a message of this chat answers an empty page.
   * @param limit The maximum number of messages to retrieve.
   * @return A QList of ChatMessage objects ordered chronologically.
   */
  virtual QList<ChatMessage> loadChatMessages( VNumber group_id, VNumber before_message_id = ID_INVALID, int limit = 50 ) = 0;

  /**
   * @brief Counts a chat's rows from just older than a cursor down to one message, that message included.
   *
   * What a page must hold to reach that message in one round trip:
   * loadChatMessages( group_id, before_message_id, count ) then ends on
   * it. **Nothing is decrypted**: one range of the page index, by the
   * same order (time, then id), every row counted as a page counts it.
   * @param group_id The chat.
   * @param before_message_id ID_INVALID to count from the newest row; otherwise the rows just older than this one.
   * @param message_uuid The message to reach.
   * @return The rows, the message's own included; -1 when the message is not in this chat, not older than the cursor, the cursor is not in this chat, or the read fails.
   */
  virtual qint64 countChatMessagesBetween( VNumber group_id, VNumber before_message_id, const QUuid& message_uuid ) = 0;

  /**
   * @brief Marks every received message of group_id the local user has not read yet as Read, and answers which ones.
   *
   * Backs Core::markChatRead(): **one statement over the unread rows**,
   * through an index that holds nothing else, no message decrypted or
   * rewritten. The read time stored is at, never earlier than the
   * message's own time. A message still held in memory for lack of disk
   * space is marked in place. **What it answers is read first, then
   * written**: while writes are held, the answer is the same and the
   * write waits, in order, for the disk -- named by those messages, so a
   * message arriving meanwhile stays unread.
   * @param group_id The chat.
   * @param at When the local user read them.
   * @return The messages marked: uuid, sender, chat; empty when none was unread.
   */
  virtual QList<ChatMessageReadMark> markChatRead( VNumber group_id, const QDateTime& at ) = 0;

  /**
   * @brief Marks the given received messages Read, those not read yet, and answers which ones -- markChatRead() for named messages.
   *
   * Backs Core::markMessageRead() (one bubble seen). Our own messages and
   * those already read are left alone and not answered.
   * @param message_uuids The messages.
   * @param at When the local user read them.
   * @return The messages marked.
   */
  virtual QList<ChatMessageReadMark> markMessagesRead( const QList<QUuid>& message_uuids, const QDateTime& at ) = 0;

  /**
   * @brief Sets one recipient's state for an own message: its row in the recipients' table, nothing else.
   *
   * **Never lowers a confirmation**, the same rule as
   * ChatMessage::updateRecipientState(): a Delivered copy never goes back
   * to Pending, Sent or Failed, a Read one never back to Delivered; the
   * first delivery and read times are kept. Whether the pair is still
   * waited for follows the state (and the chat: the room of whoever is
   * online now stops at Delivered).
   * @param message_uuid The own message.
   * @param group_id Its chat.
   * @param recipient_id The recipient whose copy moved.
   * @param state The new state.
   * @param at When it moved.
   * @return False on a genuine failure; true also when nothing matched or the change would lower the state.
   */
  virtual bool setReceiptState( const QUuid& message_uuid, VNumber group_id, VNumber recipient_id, ReceiptState state, const QDateTime& at ) = 0;

  /**
   * @brief Applies a peer's read acknowledgment to our own messages of group_id, and answers which messages changed.
   *
   * Named messages: each own message among them whose copy for
   * recipient_id is not Read yet (Pending, Sent or Delivered; a Failed copy
   * stays Failed). None named (the "mark all" form of a read receipt):
   * every own message of the chat still waited for by recipient_id --
   * the pairs in flight, found through their own index. The read time is
   * at, never earlier than the message's own time.
   * @param group_id The chat the acknowledgment names.
   * @param recipient_id Who read.
   * @param message_uuids The messages it names; empty for every one.
   * @param at When the acknowledgment arrived.
   * @return Each message whose copy became Read, with its summary read from its recipients' rows (no payload).
   */
  virtual QList<ChatMessageReceiptUpdate> markReadBy( VNumber group_id, VNumber recipient_id, const QList<QUuid>& message_uuids, const QDateTime& at ) = 0;

  /**
   * @brief Gives up the own copies undelivered for too long, and answers which ones it failed.
   *
   * Counted in this installation's active days, never calendar days: a
   * copy waits from the active day it was queued on. A copy still waiting
   * with no day of its own (saved while the disk was full) begins waiting
   * today. Then, unless term_active_days is 0 (a copy waits for ever),
   * every copy queued term_active_days or more active days ago: Pending or
   * Sent becomes Failed and stops waiting, answered; Delivered keeps its
   * state and only stops being waited for (its read), not answered,
   * since nothing a person sees changes. Read and Failed copies are never
   * touched. **What it answers is read before it is changed**: while
   * writes are held the answer is the same and the failures queue.
   * @param today_active_day Today's number in the active-day calendar; 0 (none yet) does nothing.
   * @param term_active_days How many active days a copy may wait; 0 for ever.
   * @return Each copy it failed, with its message's summary read from its recipients' rows (no payload).
   */
  virtual QList<ChatMessageReceiptUpdate> expireWaitingCopies( int today_active_day, int term_active_days ) = 0;

  /**
   * @brief Gives up what the local user still owes a recipient for too long -- its reaction or the removal, its edit or deletion -- and answers which.
   *
   * The same term and calendar as expireWaitingCopies(), counted from the
   * day of the act (setReactionPending(), setChangePending()): an edit made
   * late on an old message has a term of its own. A row with no day of its
   * own (saved while the disk was full, or before the day existed) begins
   * waiting today. Then, unless term_active_days is 0, every row whose day
   * is term_active_days or more active days ago is deleted and answered.
   * **Nothing is given up while writes are held**: the next sweep that can
   * write does it.
   * @param today_active_day Today's number in the active-day calendar; 0 (none yet) does nothing.
   * @param term_active_days How many active days an act may stay owed; 0 for ever.
   * @return Each act given up.
   */
  virtual QList<GivenUpOwedAct> expireOwedActs( int today_active_day, int term_active_days ) = 0;

  /**
   * @brief Removes recipients from an own message: their rows deleted, the copies no longer owed nor counted.
   * @return False on a genuine failure.
   */
  virtual bool withdrawRecipients( const QUuid& message_uuid, const VNumberSet& recipient_ids ) = 0;

  /**
   * @brief Sets (or replaces) reactor_id's reaction on a message: its row in the reactions' table.
   * @return False on a genuine failure; true also when the message is unknown.
   */
  virtual bool setReaction( const QUuid& message_uuid, VNumber reactor_id, const QString& emoji, const QDateTime& at ) = 0;

  /** @brief Removes reactor_id's reaction from a message; false only on a genuine failure. */
  virtual bool removeReaction( const QUuid& message_uuid, VNumber reactor_id ) = 0;

  /**
   * @brief Replaces the local reaction's outbox of a message: the recipients it (or its removal) still has to reach.
   * @param message_uuid The message.
   * @param recipient_ids Who is still owed it; empty once nobody is.
   * @param is_removal True when what is owed is the removal of the local reaction.
   * @param active_day Today's active day: the day a new act's recipients start waiting on (expireOwedActs()).
   * @param starts_waiting True for a new act (a reaction set, changed or removed): every recipient waits from active_day; false when the set only shrank, each recipient keeping its day.
   * @return False on a genuine failure.
   */
  virtual bool setReactionPending( const QUuid& message_uuid, const VNumberSet& recipient_ids, bool is_removal, int active_day, bool starts_waiting ) = 0;

  /** @brief Stars or unstars a message for the local user: one column; false only on a genuine failure. */
  virtual bool setStarred( const QUuid& message_uuid, bool starred ) = 0;

  /** @brief Records that the local user played a voice note: one column; false only on a genuine failure. */
  virtual bool setVoicePlayed( const QUuid& message_uuid ) = 0;

  /**
   * @brief A stored voice note now holds converted's audio (ChatMessageAttachment::takeConvertedVoice()), the rest of the row as it is: a 5.x's note kept as Opus.
   * @return False only on a genuine failure; true for a message no longer stored.
   */
  virtual bool setConvertedVoice( const QUuid& message_uuid, const ChatMessageAttachment& converted ) = 0;

  /** @brief Records the call a ringing invitation started here: -1 started, then its length; one column, never lowered; false only on a genuine failure. */
  virtual bool setCallLength( const QUuid& message_uuid, qint64 msecs ) = 0;

  /**
   * @brief Replaces a message's text and mentions with its sender's edit: the content written again, the edit's stamp in its column.
   *
   * **No history**: the text replaced is kept nowhere.
   * @param message_uuid The message.
   * @param text The new text.
   * @param mentions The new text's mentions.
   * @param mentions_me Whether the new text calls the local user (a received message only).
   * @param edited_at The edit's stamp.
   * @param change_shown_at Its time on this installation's clock, its own column (ChatMessage::changeShownAt()).
   * @return False on a genuine failure; true also when the message is unknown.
   */
  virtual bool editMessageText( const QUuid& message_uuid, const QString& text, const QList<ChatMention>& mentions, bool mentions_me, const QDateTime& edited_at, const QDateTime& change_shown_at ) = 0;

  /**
   * @brief Deletes a message's content for everyone: what its sender wrote is gone from this file, the row stays as the placeholder.
   *
   * The content written again emptied (ChatMessage::markDeletedForEveryone()),
   * the stamp in its column, the reactions, their outbox, the star and the
   * mention flag gone; a received message not read yet is read now (there
   * is nothing left to read, and no receipt follows); every stored reply in
   * the chat that quotes it loses its excerpt (ChatMessage::markReplyToDeleted()).
   * @param message_uuid The message.
   * @param deleted_at The deletion's stamp, also the read time of an unread one.
   * @param change_shown_at Its time on this installation's clock, its own column (ChatMessage::changeShownAt()).
   * @return False on a genuine failure; true also when the message is unknown.
   */
  virtual bool markDeletedForEveryone( const QUuid& message_uuid, const QDateTime& deleted_at, const QDateTime& change_shown_at ) = 0;

  /**
   * @brief Replaces the change outbox of an own message: the recipients its latest edit or its deletion still has to reach.
   * @param message_uuid The message.
   * @param recipient_ids Who is still owed it; empty once nobody is.
   * @param active_day Today's active day: the day a new change's recipients start waiting on (expireOwedActs()).
   * @param starts_waiting True for a new edit or deletion: every recipient waits from active_day; false when the set only shrank, each recipient keeping its day.
   * @return False on a genuine failure.
   */
  virtual bool setChangePending( const QUuid& message_uuid, const VNumberSet& recipient_ids, int active_day, bool starts_waiting ) = 0;

  /**
   * @brief Sets (or replaces) voter_id's vote on a poll, last writer wins: the poll's content written again.
   *
   * Applied to the stored poll by ChatPoll::setVote(): an older vote than
   * the one stored, or any vote on a closed poll, changes nothing.
   * @param message_uuid The poll's message.
   * @param voter_id The voter.
   * @param answers The indexes chosen; empty for a vote taken back.
   * @param at The vote's stamp.
   * @return False on a genuine failure; true also when the message is unknown or no poll.
   */
  virtual bool setPollVote( const QUuid& message_uuid, VNumber voter_id, const QList<quint8>& answers, const QDateTime& at ) = 0;

  /**
   * @brief Replaces the outbox of the local user's own vote on a poll: the recipients it still has to reach.
   * @param message_uuid The poll's message.
   * @param recipient_ids Who still has to acknowledge it; empty once nobody does.
   * @param active_day Today's active day: the day a new vote's recipients start waiting on (expireOwedActs()).
   * @param starts_waiting True for a new vote: every recipient waits from active_day; false when the set only shrank.
   * @return False on a genuine failure.
   */
  virtual bool setPollVotePending( const QUuid& message_uuid, const VNumberSet& recipient_ids, int active_day, bool starts_waiting ) = 0;

  /**
   * @brief Closes a poll with its author's count: the stored votes replaced (ChatPoll::close()), the local vote's outbox emptied.
   * @param message_uuid The poll's message.
   * @param closed_at The closing's stamp.
   * @param final_votes The author's count, voter by voter, each with its name in the record.
   * @param absentees The record's who could vote and did not.
   * @param record_known False for a closing before the record: none is kept.
   * @return False on a genuine failure; true also when the message is unknown or no poll.
   */
  virtual bool closePoll( const QUuid& message_uuid, const QDateTime& closed_at, const QHash<VNumber, ChatPollVote>& final_votes,
                          const QList<ChatPollElector>& absentees, bool record_known ) = 0;

  /**
   * @brief Counts, per chat, how many received messages are not yet marked Read, and how many of those mention the local user.
   *
   * Backs Core::loadUnreadCounts(), called once at startup to seed the
   * resident unread-count caches -- see that method's own doc comment.
   * Counted in SQL over the unread rows alone, in one query, no message decrypted.
   * @return Per-chat counts; a chat with none is simply absent from each hash, never present with a 0.
   */
  virtual UnreadCounts loadUnreadMessageCounts() = 0;

  /**
   * @brief Loads whichever of the given message ids this installation actually has a record of.
   *
   * Backs Core::onChatMessageReadRequestReceived()'s database-backed
   * answer -- unlike every other query here, this asks about a
   * specific, small, caller-chosen set of ids rather than everything
   * matching some criterion, so it is naturally bounded regardless of a
   * chat's total history length. A message id with no matching row
   * (never received, or genuinely unknown to this installation) is
   * simply absent from the result, never an error.
   * @param message_uuids The specific messages to look up.
   * @return Whichever of message_uuids this installation has a persisted (or still-pending) record of.
   */
  virtual QList<ChatMessage> loadChatMessagesByUuids( const QList<QUuid>& message_uuids ) = 0;

  /**
   * @brief Returns every chat (group_id) that has at least one persisted ChatMessage.
   *
   * Backs ChatListModel's "active chats only" filter for a private 1:1
   * chat (ChatListModel's own class comment, seeded into Core via
   * Core::loadChatIdsWithMessages()) -- the Default chat and every
   * CustomGroup are shown unconditionally regardless of this, so it only
   * ever matters for deciding whether a private chat's row appears at
   * all. Read once at startup, one index seek per chat; kept live
   * afterward via Core's own chatMessageAdded()-driven bookkeeping, not
   * re-queried again.
   * @return Every group_id with at least one row in the messages table.
   */
  virtual QSet<VNumber> loadChatIdsWithMessages() = 0;

  /**
   * @brief The message uuids of every row this device wrote with another user as its sender (a missed attempt, ChatMessage::isWrittenHere()).
   *
   * Backs Core::loadWrittenHereMessageUuids() at start: Core refuses to
   * name any of them to anyone (a reaction, a quotation), and it holds no
   * row. Read from a partial index of those rows alone, none decrypted.
   */
  virtual QSet<QUuid> loadWrittenHereMessageUuids() = 0;

  /**
   * @brief Loads the single most recent message in every chat that has at least one.
   *
   * Backs ChatListModel's own chat-list preview -- seeded into Core once
   * at startup via Core::loadLastMessages(), then kept live the same way
   * loadChatIdsWithMessages() already is (Core's own
   * chatMessageAdded()-driven bookkeeping), never re-queried. One row per
   * chat, found by the index of the conversation's own order: one
   * message decrypted per chat, since the preview shows it.
   * @return Per-chat most recent ChatMessage; a chat with no messages at all is simply absent.
   */
  virtual QHash<VNumber, ChatMessage> loadLastMessagePerChat() = 0;

  /**
   * @brief Loads the most recent reaction in every chat that has one -- the chat list's other "last activity" candidate.
   *
   * Seeded into Core once at startup (Core::loadLastReactions()), then kept
   * live by Core itself. One query over the reactions joined to their
   * messages by key: no payload opened, the message's sender is a column.
   * A stored emoji that is not one is left out.
   * @return Per-chat newest reaction; a chat without any is absent.
   */
  virtual QHash<VNumber, ChatLastReaction> loadLastReactionPerChat() = 0;

  /**
   * @brief The uuids of the newest own messages in group_id that recipient_id is still expected to acknowledge -- what a reconnect asks that peer about.
   *
   * The read cursor's asking side (Core::onReadCursorCheckCompleted()): no
   * message is decrypted, the question is answered from the recipients'
   * rows alone.
   * @param group_id The chat.
   * @param recipient_id The peer to be asked.
   * @param limit The most uuids returned, the newest first.
   * @return The uuids, the newest message first.
   */
  virtual QList<QUuid> loadOwnMessageUuidsAwaitingReadBy( VNumber group_id, VNumber recipient_id, int limit ) = 0;

  /**
   * @brief Of message_uuids, the received messages the local user has already read -- the answer to a peer's "did you read these?".
   *
   * The read cursor's answering side (Core::onReadStateCheckCompleted()):
   * one query on the uuids, no message decrypted; a message still held in
   * memory for lack of disk space counts too.
   * A message deleted here after it was read counts too, for the one who
   * sent it: its mark says so (removeChatMessage()).
   * @param message_uuids The messages asked about.
   * @param asker_uuid Who asks, the sender the deleted ones are looked for under; a null one looks at no deleted message.
   * @return The read ones, in no particular order.
   */
  virtual QList<QUuid> loadReadMessageUuids( const QList<QUuid>& message_uuids, const QUuid& asker_uuid = QUuid() ) = 0;

  /**
   * @brief Tells whether a received message was deleted here, when only its uuid is known and not who sent it.
   * @param message_uuid The message.
   * @param possible_senders Who may have sent it: the mark is of the message and its sender together.
   * @return True if one of them sent a message of this uuid that was deleted here.
   */
  virtual bool wasDeletedHere( const QUuid& message_uuid, const QList<QUuid>& possible_senders ) = 0;

  /**
   * @brief Forgets the marks of the messages deleted here too long ago.
   *
   * Counted in active days, as expireWaitingCopies(): a mark with no day of
   * its own begins today. **Nothing is forgotten while writes are held**.
   * @param today_active_day Today's number in the active-day calendar; 0 (none yet) does nothing.
   * @param term_active_days How many active days a mark is kept; 0 for ever.
   * @return How many were forgotten.
   */
  virtual int expireDeletedMessageMarks( int today_active_day, int term_active_days ) = 0;

  /**
   * @brief Loads every message with outgoing work still pending after a restart: one this local user sent that at least one recipient has not yet acknowledged as delivered (recipient still Pending or Sent), or one -- own or received -- whose local reaction, or its removal, still has to reach at least one recipient.
   *
   * Backs Core::loadUndeliveredOutgoingChatMessages() at startup: the
   * outbox, Core::m_pendingDeliveryAcks and
   * Core::m_pendingReactionDeliveries live in memory only, so without this
   * an undelivered message (or reaction) would never be sent again after a
   * restart. Found from the recipients' rows still in flight and the
   * reactions' outbox, then read whole: they are to be sent.
   * @return Every matching message, chronologically ascending; empty on error or if none.
   */
  virtual QList<ChatMessage> loadUndeliveredOutgoingChatMessages() = 0;

  /**
   * @brief Deletes a chat message row outright, by its own messageUuid(), with its recipients', reactions' and outbox rows.
   *
   * Backs Core::deleteMessageForMe() -- the "delete for me" action:
   * removes this installation's own copy alone, matching the legacy
   * codebase's only precedent (Core::clearMessagesInChat(), a whole-chat
   * clear), just scoped to one message; the peer's own copy is never
   * touched by this at all -- there is no wire message involved.
   *
   * **A received message leaves a mark**, in the same transaction: its
   * sender, if our receipt was lost, sends it again, and without the mark
   * it would come back as new. The mark is a hash of the message's uuid and
   * its sender's, the active day and whether it was read: nothing of the
   * message, nor of who wrote it. A message held in memory (low disk) goes
   * as well, and leaves its own.
   * @param message_uuid The message to remove.
   * @param active_day Today's active day, what the mark is kept from; 0 lets the next sweep stamp it.
   * @return True if the delete statement executed successfully (including if no row matched, same "not an error" precedent as removeUser()), false otherwise.
   */
  virtual bool removeChatMessage( const QUuid& message_uuid, int active_day = 0 ) = 0;

  /**
   * @brief Deletes every message of one chat outright, with their recipients', reactions' and outbox rows -- "delete conversation".
   *
   * Backs Core::clearChat(): this installation's copy of the chat alone,
   * nothing sent. **One transaction**: the chat's message uuids are read,
   * then the rows deleted in one statement, so the uuids returned are
   * exactly the rows that went; a message still held in memory while
   * writes are held (low disk) goes too, and is among them.
   * @param chat_id The chat: a private chat's peer id, a group's id, or BEEP's.
   * Every received one leaves its mark, as in removeChatMessage().
   * @param ok Optional; set to false when the statement failed (nothing was deleted).
   * @param active_day Today's active day, as in removeChatMessage().
   * @return The uuids of the messages removed; empty for a chat with none, or on failure.
   */
  virtual QList<QUuid> removeChatMessages( VNumber chat_id, bool* ok, int active_day = 0 ) = 0;

  /**
   * @brief Judges the next messages due by their chat's rule, and changes nothing: the count shown before a rule is chosen.
   *
   * MessageRetention::judge() decides each, from what the rows say; a
   * payload is opened only for a message nothing else keeps, to see an
   * invitation or a poll. One that cannot be opened is kept.
   * @param sweep Each chat's date and what the rows do not say.
   * @param from Where the batch before ended; a default one begins.
   * @param max_messages How many messages to judge at most.
   */
  virtual MessageRetentionBatch judgeDueMessages( const MessageRetentionSweep& sweep, const MessageRetentionCursor& from, int max_messages ) = 0;

  /**
   * @brief Judges as judgeDueMessages() and deletes what goes, in one transaction: the rows with their child rows, their transfers' rows, a mark for each received one.
   *
   * A message something pending holds for the first time has its day
   * written. **Nothing is done while writes are held** (low disk).
   * @return What went; its ok false, and nothing deleted, on a failure.
   */
  virtual MessageRetentionBatch deleteDueMessages( const MessageRetentionSweep& sweep, const MessageRetentionCursor& from, int max_messages ) = 0;

  /**
   * @brief Moves every message of one chat into another, with their reactions -- a contact's old identity linked to her new one.
   *
   * Backs Core::linkContact(): the old private chat's messages join the new
   * one, each keeping its sender, time and state. **One transaction** over
   * the messages' and their reactions' chat id; a message still held in
   * memory while writes are held (low disk) moves too.
   * @param from_chat_id The chat whose messages move: the old identity's private chat.
   * @param to_chat_id The chat they join: the new identity's private chat.
   * @param ok Optional; set to false when the statements failed (nothing moved).
   * @return How many messages moved; 0 for a chat with none, or on failure.
   */
  virtual int moveChatMessages( VNumber from_chat_id, VNumber to_chat_id, bool* ok ) = 0;

  /**
   * @brief Retrieves the highest VNumber identifier stored across the users table.
   * @return The maximum VNumber found in storage, or ID_START (never 0/ID_INVALID) if the table is empty -- VNumberManager's own counters start at ID_START, so this is the neutral seed value that reproduces today's default behavior on a fresh database.
   */
  virtual VNumber maxUserId() = 0;

  /**
   * @brief Persists a remote User into storage (upserted by id).
   * @param user The User to be saved (already containing a valid VNumber id).
   * @return True if the user was stored successfully, false otherwise.
   */
  virtual bool saveUser( const User& user ) = 0;

  /**
   * @brief Loads every persisted remote User.
   * @return A QList of every User row currently in storage, in no particular order.
   */
  virtual QList<User> loadUsers() = 0;

  /**
   * @brief Deletes a remote User row outright, by id.
   *
   * Backs Core::removeInactiveUsers() -- the User was already confirmed
   * removable (no remaining CustomGroup membership references it) before
   * this is ever called; this method itself has no such opinion, it just
   * deletes the row.
   * @param user_id The user to remove.
   * @return True on success (including a no-op delete of an id no longer present); false on a real failure (e.g. a closed database).
   */
  virtual bool removeUser( VNumber user_id ) = 0;

  /**
   * @brief Retrieves the highest VNumber identifier stored across the groups table.
   * @return The maximum VNumber found in storage, or ID_START (never 0/ID_INVALID) if the table is empty -- same reasoning as maxUserId().
   */
  virtual VNumber maxGroupId() = 0;

  /**
   * @brief Persists a CustomGroup into storage (upserted by id).
   * @param group The Group to be saved (already containing a valid VNumber id).
   * @return True if the group was stored successfully, false otherwise.
   */
  virtual bool saveGroup( const Group& group ) = 0;

  /**
   * @brief Loads every persisted CustomGroup.
   * @return A QList of every Group row currently in storage, in no particular order.
   */
  virtual QList<Group> loadGroups() = 0;

  /**
   * @brief Inserts or replaces a file_transfers row, upserted by its own (messageId, peerUuid, direction) composite key.
   *
   * Deliberately not disk-space-deferred the way
   * saveChatMessage()/saveUser()/saveGroup() are: this table's own rows
   * are tiny bookkeeping (paths, offsets, a hash), and the real
   * disk-space risk in a file transfer is the file's own bytes on disk,
   * a concern the transfer engine handles itself
   * (Core::acceptFileTransfer() checks the free space before it accepts
   * a download).
   * @param record The FileTransferRecord to persist.
   * @return True if the row was written successfully, false otherwise.
   */
  virtual bool saveFileTransfer( const FileTransferRecord& record ) = 0;

  /**
   * @brief Updates only the `state` column of an existing file_transfers row, by its composite key.
   *
   * Deliberately a narrow `UPDATE`, not `saveFileTransfer()`'s own
   * `INSERT OR REPLACE`: a state-only transition (e.g. a peer's incoming
   * `FileTransferRequest`/`FileTransferControl` advancing a Send-side
   * row) is often handled by a code path that never had the row's other
   * fields (`localPath`/`contentHash`/`fileSize`) resident to begin with
   * (`Core` keeps no general-purpose `FileTransferRecord` repository --
   * see this interface's own `saveFileTransfer()` comment) -- re-upserting
   * a sparse record built from scratch would silently wipe those columns
   * back to empty. A caller that *does* already hold the full record in
   * memory (e.g. `Core::acceptFileTransfer()`, sourced from its own
   * short-lived pending-offers map) still uses `saveFileTransfer()`
   * instead, since it has every field on hand anyway.
   * @param message_id The announcing ChatMessage's own messageUuid().
   * @param peer_uuid The other party in this specific transfer.
   * @param direction Which side of the transfer this installation is on.
   * @param state The new state to set.
   * **A `Canceled` row keeps that state**: a cancel is final, so a late
   * update from the transfer's own teardown never reopens it; only a
   * fresh `saveFileTransfer()` replaces the row.
   * @param held_by Who keeps the row paused, read only when state is Paused: None leaves a person's earlier hold as it is; any other state clears the hold.
   * @return True if the update statement executed successfully (including if no row matched -- same "not an error" precedent as removeUser()), false otherwise.
   */
  virtual bool updateFileTransferState( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, FileTransferState state, FileTransferHold held_by = FileTransferHold::None ) = 0;

  /**
   * @brief Records why a transfer ended on the peer's word: `reject_reason` of the row, by its key -- a Send row's reject, or a Receive row's NoLongerAvailable.
   *
   * The same narrow `UPDATE` as updateFileTransferState(), which records
   * the Rejected state itself just before this; kept so a restart still
   * says why (FileTransferRecord::rejectReason).
   * @param message_id The announcing ChatMessage's own messageUuid().
   * @param peer_uuid The peer that rejected it (or that can no longer send it).
   * @param direction Send for a reject of our offer, Receive for the sender's Unavailable.
   * @param reason The reason its reject named.
   * @return True if the update statement executed successfully (including if no row matched), false otherwise.
   */
  virtual bool updateFileTransferRejectReason( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction,
                                               FileTransferControlPayload::Reason reason ) = 0;

  /**
   * @brief Updates only the `bytes_checkpoint` column of an existing file_transfers row, by its composite key.
   *
   * Same narrow-`UPDATE` reasoning as `updateFileTransferState()` -- the
   * active chunk-streaming loop (`Core`'s own resident `ActiveSendTransfer`/
   * `ActiveReceiveTransfer` bookkeeping, not persisted) checkpoints
   * progress periodically without ever holding a row's other fields
   * resident to safely re-upsert.
   * @param message_id The announcing ChatMessage's own messageUuid().
   * @param peer_uuid The other party in this specific transfer.
   * @param direction Which side of the transfer this installation is on.
   * @param bytes_checkpoint The new checkpoint offset.
   * @return True if the update statement executed successfully (including if no row matched), false otherwise.
   */
  virtual bool updateFileTransferCheckpoint( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, FileSizeType bytes_checkpoint ) = 0;

  /**
   * @brief Loads one transfer's own record by its composite key.
   * @param message_id The announcing ChatMessage's own messageUuid().
   * @param peer_uuid The other party in this specific transfer.
   * @param direction Which side of the transfer this installation is on.
   * @return The matching FileTransferRecord; a default-constructed one (state() == FileTransferState::None) if no row matches or on error.
   */
  virtual FileTransferRecord loadFileTransfer( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction ) = 0;

  /**
   * @brief Loads every transfer record still in Accepted, Requesting, Transferring, or Paused state.
   *
   * Backs both the reconnect-triggered auto-resume scan
   * (Core::onFileTransferActiveRowsForPeerRequested(), filtered
   * client-side to one peer) and the app-restart scan
   * (Core::loadPersistedActiveFileTransfers()). **Accepted included**: a
   * Receive-side offer accepted while the concurrency cap was full has no
   * resident activation closure to survive a restart -- reloading its row
   * here lets Core re-derive and re-queue that activation from scratch.
   * @return Every matching record, in no particular order; empty on error or if none.
   */
  virtual QList<FileTransferRecord> loadActiveFileTransfers() = 0;

  /**
   * @brief Loads every transfer record sharing one announcing ChatMessage's own messageUuid(), regardless of state.
   *
   * message_id alone is not this table's own primary key (see the
   * composite `(message_id, peer_uuid, direction)` key's own comment on
   * `file_transfers`) -- a group-chat attachment has one independent
   * Send-side row per recipient, so this can legitimately return more
   * than one row. Backs the console's `get_file_transfer` command:
   * unlike loadActiveFileTransfers() and
   * loadPendingIncomingFileOffers(), which both narrow to specific
   * states for their own specific internal callers, this returns a
   * transfer's *complete* history regardless of state --
   * `Completed`/`Failed`/`Rejected`/`Canceled` included.
   * @param message_id The announcing ChatMessage's own messageUuid().
   * @return Every matching record, in no particular order; empty on error or if none.
   */
  virtual QList<FileTransferRecord> loadFileTransfersByMessageId( const QUuid& message_id ) = 0;

  /**
   * @brief Loads every file transfer record of one chat's messages, whatever its state -- what "delete conversation" removes.
   *
   * loadFileTransfersByMessageId() for the whole chat at once: the stored
   * messages' records in one query, a message still held in memory while
   * writes are held (low disk) looked up on its own. **Deliberately one
   * query, not one per message**: a chat of tens of thousands of
   * messages would otherwise cost as many statements on the database
   * thread. Read before removeChatMessages(), which forgets the chat's
   * message uuids.
   * @param chat_id The chat: a private chat's peer id, a group's id, or BEEP's.
   * @return Every matching record, in no particular order; empty on error or if none.
   */
  virtual QList<FileTransferRecord> loadFileTransfersOfChat( VNumber chat_id ) = 0;

  /**
   * @brief Loads the Receive-side rows from one peer that reached Completed at most max_age_days ago -- the downloads whose final acknowledgement goes to that peer again when it connects.
   *
   * **Deliberately read, not remembered**: the sender's row of such a
   * download may still be Paused, waiting for the final ack that died
   * with the last link, across a restart of either side. A list kept in
   * memory lost it at the restart; the age bound
   * (`FileTransfer/FinalAckResendDays`) replaces its count. Completed
   * only: a download that failed its hash check is Failed, and the
   * sender must serve its retry, never read an ack for it. **The age is
   * counted on the clock that stamped updated_at**
   * (updateFileTransferState(), the database thread's system clock),
   * never on Core's clamped one: a clamp would otherwise put every row
   * out of reach.
   * @param peer_uuid The sender of the downloads.
   * @param max_age_days How many days back from now updated_at may be.
   * @return Every matching record, the newest first; empty on error or if none.
   */
  virtual QList<FileTransferRecord> loadCompletedDownloadsFrom( const QUuid& peer_uuid, int max_age_days ) = 0;

  /**
   * @brief Loads every Receive-side transfer record still Offered -- an incoming attachment awaiting an accept/reject decision.
   *
   * Backs the app-restart reload: without this, an offer a peer sent
   * before this installation's last restart would remain visible in
   * chat history but Core::acceptFileTransfer()/rejectFileTransfer()
   * would no longer recognize it (see
   * Core::m_pendingIncomingFileOffers's own doc comment).
   * @return Every matching record, in no particular order; empty on error or if none.
   */
  virtual QList<FileTransferRecord> loadPendingIncomingFileOffers() = 0;

  /**
   * @brief Gives every still-Offered Send row that carries no active day one -- the first half of the offer-expiry sweep.
   *
   * A row written before `offered_active_day` existed carries 0, and the
   * only thing it does carry is a date stamped by the very clock not to be
   * trusted. Its count therefore starts today, exactly as
   * Core::removeInactiveUsers() does for a user never stamped: errs on the
   * side of keeping an offer a little longer, once.
   * @param today_active_day ActiveDayCalendar::today(), 1 or more.
   * @return False on error; the sweep then simply tries again on its next run.
   */
  virtual bool stampUnstampedOfferedFileTransfers( int today_active_day ) = 0;

  /**
   * @brief Loads every Send-side transfer record still Offered past its own TTL -- the offer-expiry sweep.
   *
   * Scoped to `Offered` and `Send` only, deliberately never `Requesting`/
   * `Transferring`/`Paused` -- a transfer that has already shown real
   * progress or recipient interest earns different treatment than an
   * offer nobody ever touched (see that section's own reasoning).
   *
   * **Counted in this installation's own active days, never against the
   * wall clock**: against it, a system clock at 2099 would make every
   * pending offer seventy years old, and a PC switched off for a
   * fortnight would expire offers over days nobody could have fetched
   * them. A row still carrying 0 is skipped here and stamped by
   * stampUnstampedOfferedFileTransfers() instead.
   * @param today_active_day ActiveDayCalendar::today(), 1 or more.
   * @param ttl_active_days How many active days an untouched offer survives.
   * @return Every matching record, in no particular order; empty on error or if none.
   */
  virtual QList<FileTransferRecord> loadExpiredOfferedFileTransfers( int today_active_day, int ttl_active_days ) = 0;

  /**
   * @brief Looks up a Completed Receive record sharing an exact content hash, for the receive-side dedup check.
   *
   * Receive rows only: a Send row's local copy lives in the managed send
   * cache, which may evict it at any time, not where the user saved a
   * download.
   * **Only the same sender's rows** when sender_uuid is given: whether
   * this person holds a file is never answered to someone who did not
   * send it.
   * @param content_hash The SHA-256 digest to look for.
   * @param sender_uuid The offering peer's privateUuid(); a null uuid looks at every sender's rows (a voice note's vault reuse, which answers nobody).
   * @return A matching Completed record, the most recently updated; a default-constructed one (state() == FileTransferState::None) if none is found or on error.
   */
  virtual FileTransferRecord findCompletedFileTransferByContentHash( const QByteArray& content_hash, const QUuid& sender_uuid ) = 0;

  /**
   * @brief Every Send record of one chat sharing an exact content hash that is still open -- Offered, Requesting, Transferring or Paused -- so the person can be asked before it goes again.
   * @param content_hash The SHA-256 digest to look for.
   * @param chat_id The chat, as messages.group_id holds it: the group's id, or a private chat's peer id.
   * @return The matching records, one per peer and message; empty if none or on error.
   */
  virtual QList<FileTransferRecord> findUnfinishedSendFileTransfersInChatByContentHash( const QByteArray& content_hash, VNumber chat_id ) = 0;

  /**
   * @brief True if any file_transfers row anywhere still references content_hash, in *any* state: a terminal (Completed) row still counts.
   *
   * Backs `DatabaseCache`'s own `voice_message_vault` reference
   * counting -- that table lives in a separate file (`beecache.db`, not
   * `beebeep.db`), so it has no `file_transfers` rows of its own to
   * query; this method is the bridge, queried against *this*
   * (`beebeep.db`) database before a caller decides whether it is safe
   * to delete an entry over there. A file BeeBEEP made still needs its
   * vaulted bytes, to play, open or send again, for as long as any
   * ChatMessage referencing that content survives.
   * @param content_hash The SHA-256 digest to check.
   * @return True if at least one row anywhere has this hash; false if none exist, or on error (fails closed: a check that cannot answer keeps the entry).
   */
  virtual bool hasAnyFileTransferReferencingContentHash( const QByteArray& content_hash ) = 0;

  /**
   * @brief The content hash of message_id's copy to let go from the vault: a picture BeeBEEP reduced or converted whose every row is settled; empty otherwise.
   *
   * **Settled** is Completed or Rejected -- never Failed, which a retry
   * reopens -- or a row of message_id whose peer is in settled_peer_uuids
   * (one the offer's TTL just expired: stored Failed). Every row of the
   * content counts, in any message: the same copy may serve another.
   * Fails closed: a query that does not run lets nothing go.
   * @param message_id The Send message whose rows just moved.
   * @param settled_peer_uuids Its rows to count as settled whatever their state.
   */
  virtual QByteArray settledCreatedCopyHash( const QUuid& message_id, const QList<QUuid>& settled_peer_uuids ) = 0;

  /**
   * @brief Deletes a transfer record outright, by its composite key.
   * @param message_id The announcing ChatMessage's own messageUuid().
   * @param peer_uuid The other party in this specific transfer.
   * @param direction Which side of the transfer this installation is on.
   * @return True if the delete statement executed successfully (including if no row matched), false otherwise.
   */
  virtual bool removeFileTransfer( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction ) = 0;

  /**
   * @brief Inserts or updates a known_addresses row, upserted by its own (userUuid, networkAddress) composite key, then prunes that peer's rows.
   *
   * The address a peer was last reached at, kept so that a restart can
   * dial it again (Core::loadSavedKnownAddresses()). Never encrypted at
   * rest, same reasoning as file_transfers -- an IP:port pair is not
   * sensitive message content. A name and an Origin::ByHand mark already
   * saved are never lost by a later write without them.
   * @param known_address The KnownAddress to persist.
   * @param retention The rules the peer's rows are judged by after the write.
   * @param now The present time the rules' age is measured from.
   * @return True if the row was written successfully, false otherwise.
   */
  virtual bool saveKnownAddress( const KnownAddress& known_address, const KnownAddressRetention& retention, const QDateTime& now ) = 0;

  /**
   * @brief Judges every known_addresses row by retention and deletes or merges what it says, at a start.
   * @param retention The rules.
   * @param now The present time the rules' age is measured from.
   * @return The number of rows deleted; -1 on error.
   */
  virtual int pruneKnownAddresses( const KnownAddressRetention& retention, const QDateTime& now ) = 0;

  /**
   * @brief Deletes known_addresses rows the person no longer wants tried (Core::removeAddedAddress()).
   * @param rows The rows; only their user and address identify them.
   * @return False on error.
   */
  virtual bool deleteKnownAddresses( const QList<KnownAddress>& rows ) = 0;

  /**
   * @brief Loads every persisted known_addresses row.
   *
   * Backs Core::loadSavedKnownAddresses()'s own startup reconnect pass --
   * same "load once at startup, kept live afterward via ordinary
   * bookkeeping, never re-queried" shape as loadChatIdsWithMessages().
   * @return Every row currently in the known_addresses table, in no particular order; empty on error or if none.
   */
  virtual QList<KnownAddress> loadKnownAddresses() = 0;

  /**
   * @brief Inserts or replaces a blocked_users row, upserted by its own userUuid.
   *
   * A blocked peer stays blocked across restarts
   * (Core::loadSavedBlockedUsers()). Never encrypted at rest, same
   * reasoning as known_addresses -- a peer's uuid and profile name
   * snapshot are not sensitive message content.
   * @param blocked_user The BlockedUser to persist.
   * @return True if the row was written successfully, false otherwise.
   */
  virtual bool saveBlockedUser( const BlockedUser& blocked_user ) = 0;

  /**
   * @brief Deletes a blocked_users row by its userUuid.
   * @param user_uuid The peer to unblock.
   * @return True if the delete statement executed successfully (including if no row matched), false otherwise.
   */
  virtual bool removeBlockedUser( const QUuid& user_uuid ) = 0;

  /**
   * @brief Loads every persisted blocked_users row.
   *
   * Backs Core::loadSavedBlockedUsers()'s own startup pass -- same "load
   * once at startup, kept live afterward via ordinary bookkeeping, never
   * re-queried" shape as loadKnownAddresses().
   * @return Every row currently in the blocked_users table, in no particular order; empty on error or if none.
   */
  virtual QList<BlockedUser> loadBlockedUsers() = 0;

  /**
   * @brief Inserts or replaces a group_acceptances row, upserted by its groupUuid.
   *
   * **Encrypted at rest**: which groups we are joining is ours alone.
   * @param acceptance The GroupAcceptance to persist; ignored (false) when invalid.
   * @return True if the row was written successfully, false otherwise.
   */
  virtual bool saveGroupAcceptance( const GroupAcceptance& acceptance ) = 0;

  /**
   * @brief Deletes a group_acceptances row by its group uuid.
   * @return True if the delete statement executed successfully (including if no row matched), false otherwise.
   */
  virtual bool removeGroupAcceptance( const QUuid& group_uuid ) = 0;

  /**
   * @brief Loads every readable group_acceptances row -- Core::loadSavedGroupAcceptances()'s startup pass, beside the groups.
   * @return Every readable row, in no particular order; empty on error or if none.
   */
  virtual QList<GroupAcceptance> loadGroupAcceptances() = 0;

  /**
   * @brief Upserts one plugin_outbox row by (session, recipient, sequence) -- a DeliveryClass::Durable PluginData awaiting its receipt.
   * @param entry The entry to persist; ignored (false) when invalid.
   */
  virtual bool savePluginOutboxEntry( const PluginOutboxEntry& entry ) = 0;

  /** @brief Deletes the plugin_outbox row of (session, recipient, sequence); true also when there was none. */
  virtual bool removePluginOutboxEntry( const QUuid& session_uuid, const QUuid& recipient_uuid, quint32 sequence ) = 0;

  /** @brief Loads every readable plugin_outbox row -- Core::loadSavedPluginOutbox()'s startup pass. */
  virtual QList<PluginOutboxEntry> loadPluginOutbox() = 0;

  /** @brief Upserts one plugin_sessions row by session uuid -- a persistent plugin session's record. */
  virtual bool savePluginSession( const PluginSession& session ) = 0;

  /** @brief Deletes the plugin_sessions row of session_uuid; true also when there was none. */
  virtual bool removePluginSession( const QUuid& session_uuid ) = 0;

  /** @brief Loads every readable plugin_sessions row -- Core::loadSavedPluginSessions()'s startup pass. */
  virtual QList<PluginSession> loadPluginSessions() = 0;

  /**
   * @brief Inserts or replaces the chat_drafts row of draft.chatId -- the composer's unsent text of one chat.
   *
   * **Encrypted at rest**: what someone was writing is theirs alone. Under
   * low disk space the draft is held in memory and written by the next
   * reevaluateDiskSpaceAndFlushPendingWrites() that can, like a user or a
   * group.
   * @param draft The draft to persist; ignored (false) when its chat id is invalid or it is empty.
   * @return True if the row was written now, false when it failed or was held.
   */
  virtual bool saveChatDraft( const ChatDraft& draft ) = 0;

  /**
   * @brief Deletes the chat_drafts row of chat_id, and a copy held for lack of disk space.
   * @return True if the delete statement executed (a missing row included), false otherwise.
   */
  virtual bool deleteChatDraft( VNumber chat_id ) = 0;

  /**
   * @brief Loads every readable chat_drafts row -- Core::loadSavedChatDrafts()'s startup pass, one row per chat at most.
   * @return Every readable, non-empty draft, in no particular order; empty on error or if none.
   */
  virtual QList<ChatDraft> loadChatDrafts() = 0;

  /**
   * @brief Inserts or replaces the preset_messages row of preset.id, at position -- one of the user's ready-made texts.
   *
   * **Encrypted at rest**: a preset may hold an IBAN, a phone number, an
   * address. Under low disk space it is held in memory and written by the
   * next reevaluateDiskSpaceAndFlushPendingWrites() that can, like a draft.
   * @param preset The preset to persist; ignored (false) when its id is invalid or its text blank.
   * @param position Its index in the user's order, 0 first.
   * @return True if the row was written now, false when it failed or was held.
   */
  virtual bool savePresetMessage( const PresetMessage& preset, int position ) = 0;

  /**
   * @brief Deletes the preset_messages row of id, and a copy held for lack of disk space.
   * @return True if the delete statement executed (a missing row included), false otherwise.
   */
  virtual bool removePresetMessage( VNumber id ) = 0;

  /**
   * @brief Rewrites every preset_messages row's position from ids, in one statement group: ids.at( 0 ) gets 0, and so on.
   *
   * Held in memory under low disk space, the latest order replacing an
   * older one held, and written after the held presets themselves. An id
   * with no row is skipped.
   * @return True if every position was written now, false when it failed (nothing changed) or was held.
   */
  virtual bool savePresetMessageOrder( const QList<VNumber>& ids ) = 0;

  /**
   * @brief Loads every readable preset_messages row, in the user's order (position, then id) -- PresetMessageList::loadSavedPresetMessages()'s startup pass.
   * @return Every readable preset with its id; empty on error or if none.
   */
  virtual QList<PresetMessage> loadPresetMessages() = 0;

  /**
   * @brief Re-checks current disk-space availability and, if no longer degraded, attempts to write out everything deferred while it was.
   *
   * Meant to be called periodically (see DatabaseTaskRunner::onTickEvent()),
   * not per write -- a single availability check here also serves as the
   * one moment a tier *transition* (entering or leaving degraded mode) can
   * be detected and reported, since every individual save already
   * re-evaluates the same tier on its own for the immediate defer/write
   * decision. A backend with no notion of disk-space degradation (a future
   * NoSQL/mock implementation) can return a default-constructed
   * DatabaseFlushResult unconditionally.
   * @return Whether a tier transition just happened, and every chat message actually flushed this pass (full objects, current state).
   */
  virtual DatabaseFlushResult reevaluateDiskSpaceAndFlushPendingWrites() = 0;

  /**
   * @brief Reports whether this backend is currently deferring writes for lack of disk space.
   *
   * Primarily a test seam -- lets a test assert the tier state directly
   * without having to drive a full periodic-sweep cycle to observe it.
   * @return True if currently degraded (writes are being queued in memory, not persisted).
   */
  [[nodiscard]] virtual bool isWriteDegraded() const = 0;
};

// Declare types to allow cross-thread signal/slot parameters
Q_DECLARE_METATYPE( DatabaseInterface* )
Q_DECLARE_METATYPE( std::shared_ptr<DatabaseInterface> )

#endif // MM_DATABASEINTERFACE_H
