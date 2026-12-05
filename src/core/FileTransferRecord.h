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

#ifndef MM_FILETRANSFERRECORD_H
#define MM_FILETRANSFERRECORD_H

#include "CoreTypes.h"
#include "FileTransferControlPayload.h"
#include "FileTransferHold.h"
#include "FileTransferState.h"
#include "VaultKind.h"

#include <QByteArray>
#include <QDateTime>
#include <QMetaType>
#include <QString>
#include <QUuid>

#include <optional>

/**
 * @struct FileTransferRecord
 * @brief One row of the `file_transfers` table.
 *
 * Plain data holder with no invariants of its own to protect (a
 * bare-field struct). Deliberately separate from ChatMessageAttachment:
 * an attachment is static metadata announced once, while a transfer's
 * own progress changes constantly and -- for a group chat -- exists
 * independently **per recipient**, one row per (messageId, peerUuid,
 * direction). Never encrypted at rest the way
 * `messages`/`users`/`groups.payload` are: this table holds no message
 * content, only bookkeeping already visible from the filesystem itself
 * (paths, offsets, a hash), so the usual per-row encryption cost buys
 * nothing here.
 */
struct FileTransferRecord
{
  /**
   * @enum Direction
   * @brief Which side of the transfer this installation is on.
   *
   * Explicit, append-only numeric values: persisted in the `direction`
   * column, so this crosses a version boundary the same way
   * FileTransferState does, even though it is a disk-only concern, never a
   * wire one.
   */
  enum class Direction : quint8 {
    Send    = 0, /**< This installation holds the file's bytes and streams them out. */
    Receive = 1  /**< This installation is receiving the file's bytes. */
  };

  QUuid messageId;     /**< The announcing ChatMessage's own messageUuid() -- the correlation key for FileTransferRequest/FileChunk/FileChunkAck/FileTransferControl. */
  QUuid peerUuid;      /**< The other party in this specific transfer. */
  Direction direction{ Direction::Send };
  QString localPath;   /**< Source path (Send) or temp/destination path (Receive). */
  /**
   * The attachment's own original file name
   * (ChatMessageAttachment::fileName, duplicated here rather than looked up
   * from the announcing ChatMessage's own encrypted payload each time).
   * Needed on the Receive side to name the file in its real user-visible
   * destination -- and,
   * like localPath/contentHash, this is exactly the kind of already
   * filesystem-visible bookkeeping this table's own doc comment says is fine
   * to duplicate unencrypted.
   */
  QString fileName;
  QByteArray contentHash; /**< SHA-256 of the complete file; see ChatMessageAttachment::contentHash's own comment. */
  FileSizeType fileSize{ 0 };
  FileSizeType bytesCheckpoint{ 0 }; /**< Last confirmed-safe offset -- deliberately lags the true on-disk/socket offset: a resume always truncates the partial file to this value first. */
  // FileTransferState::None, not Offered: a default-constructed record is
  // this struct's own "not found" marker (see DatabaseInterface::loadFileTransfer()'s
  // own doc comment) -- a caller actually building a fresh record always
  // sets state explicitly to Offered itself, the same way ChatMessage's
  // own default-constructed state is never mistaken for a real message.
  FileTransferState state{ FileTransferState::None };
  /** Who keeps this row Paused; always None in any other state (DatabaseMain clears it on the way out of Paused). */
  FileTransferHold heldBy{ FileTransferHold::None };
  QDateTime updatedAt;
  /**
   * The active day (ActiveDayCalendar::today()) on which this
   * installation first offered the file, for a Send row; 0 on a Receive
   * row and on any row written before the column existed.
   *
   * **Deliberately a count of this installation's own active days, not
   * updatedAt**: compared with the wall clock, updatedAt would let a
   * system clock at 2099 make every pending offer seventy years old and
   * fail it at once, and a PC simply switched off for a fortnight would
   * expire offers over days nobody could have fetched them. Stamped once,
   * where the Send row is created, and carried unchanged afterwards --
   * unlike updatedAt, which every state change moves.
   */
  int offeredActiveDay{ 0 };
  /**
   * Send side, once the peer rejected the offer: the reason its reject
   * named; Receive side, once this installation rejected one on its own
   * (LocalError: not enough free disk space): the reason it sent, or the
   * sender's Unavailable (NoLongerAvailable: no retry reopens it) -- the
   * wire's own enum, FileTransferControlPayload::Reason, so one set of
   * values means the same thing on the wire and on disk. Persisted in
   * `reject_reason` (-1 for none: 0 is already UserDeclined), a stored
   * value outside [0, NumReasons) reads back as none. Absent for a row
   * never rejected, a Receive row the person declined, or one rejected by
   * a build that did not record it.
   */
  std::optional<FileTransferControlPayload::Reason> rejectReason;
  /**
   * What BeeBEEP made this attachment as, when it did (VaultKind): its
   * bytes belong in beecache.db's vault under contentHash, never in a
   * file of its own; once there, `localPath` is empty. Absent for a
   * person's own file, sent from its original, and for every received
   * file but a voice note (the others go to the person's folder). Kept
   * here, as `fileName` is, because the serving and completion steps do
   * not have the announcing ChatMessage resident; `file_transfers.vault_kind`
   * in clear (the kind plus one, 0 for none) so the start's sweep of the
   * vault is one SELECT.
   */
  std::optional<VaultKind> vaultKind;

  /** @brief The attachment is a recorded voice note (ChatMessageAttachment::isVoiceMessage): vaultKind is Voice. */
  [[nodiscard]] bool isVoiceMessage() const noexcept { return vaultKind == VaultKind::Voice; }
  /**
   * Send side: the path the person chose to send, served from where it is
   * and what a click on the sent attachment opens. Empty on a Receive row
   * and on a file BeeBEEP made (vaultKind: in the vault by content hash) --
   * but a picture reduced or converted keeps its original here: opened and
   * made again by a forward, **never served** (the vault's copy is).
   */
  QString sourcePath;

  /**
   * The original's last change (ms since the epoch, UTC) when it was hashed
   * for the offer, beside fileSize: a serve that finds either changed sends
   * nothing and ends the row SourceChanged. 0 on a Receive row, a voice note
   * and any row from before it was kept: no check then.
   */
  qint64 sourceModifiedMsecs{ 0 };

  /**
   * Receive side, Completed: the saved file's last change (ms since the
   * epoch, UTC) when it was renamed into its place. With savedFileId and
   * fileSize it tells that file from another put at localPath since
   * (SavedFileIdentity). 0 on any other row and on a row from before it
   * was kept: not judged, the size alone.
   */
  qint64 savedModifiedMsecs{ 0 };

  /** Receive side, Completed: the saved file's id on its volume (SavedFileIdentity::fileIdOf()); empty when not known, not judged. */
  QString savedFileId;
};

Q_DECLARE_METATYPE( FileTransferRecord )
Q_DECLARE_METATYPE( FileTransferRecord::Direction )

#endif // MM_FILETRANSFERRECORD_H
