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

#ifndef MM_BACKUPRESTORE_H
#define MM_BACKUPRESTORE_H

#include "BackupEntryKind.h"
#include "BackupRestoreResult.h"
#include "BackupSecretsPayload.h"
#include "SetAside.h"

#include <QByteArray>
#include <QFile>
#include <QList>
#include <QString>
#include <QVariantMap>

#include <functional>
#include <memory>

class BackupFileReader;
class EncryptedFileSecretStore;
class QDateTime;
class QSettings;

/**
 * @class BackupRestore
 * @brief Restores a `.beebackup` into a data folder at a start, before any store or database of it is open.
 *
 * Synchronous, on the thread that runs the start (Core's), while nothing
 * in the data folder is open: a restore replaces what every service reads.
 * readHeader(), then unpack() with the password -- step (a):
 *
 * **(a) One pass over the whole file, nothing moved.** The free space
 * first: the file's size bounds every entry's content, plus the data
 * folder's own floor. Then every tag or the digest is checked and each
 * entry of a kind this build knows is streamed into `backup-copies/`
 * (BackupCopies) under its kind's name, the settings and the secrets held
 * in memory. Only after the End is anything of it trusted, and then:
 * - **Refused as damaged** (what our export never writes, so a file made
 *   by something else): a second entry of a kind this build knows, no
 *   main database, no secrets, a settings or secrets entry that does not
 *   decode or is larger than any of ours, **a settings entry carrying a
 *   key SettingsPortability calls Never** (the master secret, a secret's
 *   place: refused whole, the key named in the log).
 * - **Each database copy is a file from outside until proved otherwise**:
 *   opened read-only by a connection of its own, with the schema not
 *   trusted (`trusted_schema`, as every DatabaseConnection), cell sizes
 *   checked and no memory map -- then `PRAGMA quick_check` must answer
 *   exactly "ok", and no trigger or view may be in its schema (ours has
 *   none), or the file is damaged. The main database's
 *   `min_reader_version` (DatabaseMain::readMinimumReader(), the rule
 *   open() applies) above this build is NewerBuild; missing or not a
 *   number, damaged: our export copies a file DatabaseMain opened, which
 *   always holds one.
 *
 * Any refusal sweeps the copies and wipes what was held; WrongPassword is
 * the one result after which unpack() may be called again, with another
 * password. A kind this build does not know is read (its tags checked)
 * and skipped.
 *
 * Then install() -- steps (b) and (c):
 *
 * **(b) What is there is set aside, never deleted**: the databases with
 * their journals and the avatar are moved into a SetAside entry
 * (`<stamp>-restore`), and **copies** of `beebeep6.ini` and
 * `beebeep.secrets` go into the same entry. Never moved: the ini may hold
 * this computer's master secret, and the secrets stay sealed under it.
 * **(c) The restore**: the copies renamed into place, the travelling
 * settings applied (SettingsPortability::apply(), what is this computer's
 * untouched), the secrets written through the open store in one save
 * (EncryptedFileSecretStore::writeAll(), under the master already read).
 *
 * **What a power cut may undo is ordered by syncs** (DiskSync, never
 * fatal: a volume that cannot sync a folder is logged and the restore goes
 * on): each copy synced as it is written, the copies' folder before (b),
 * the data folder after each marker is written, the entry and the data
 * folder after (b), the data folder and the copies' folder after (c)'s
 * renames and again after the settings and the secrets, then the marker
 * removed and the data folder synced once more.
 *
 * **The marker** (`restore-in-progress` in the data folder, saved and
 * synced) is written before (b), naming its stamp, again before (c),
 * naming the entry and the files (c) puts in place, and removed when (c)
 * is done. A failure in (c) puts everything back at once (putBack()) and
 * leaves the marker saying "undone"; a crash leaves it as it was, and the
 * next start puts back the same way before anything reads the folder.
 * Either way the start after says so (sentence 21) -- putBack()'s
 * PutBack.
 */
class BackupRestore
{
public:
  /** @brief The bytes free on the volume of a path; -1 when unknown. */
  using FreeSpace = std::function<qint64( const QString& path )>;
  /** @brief Removes the file at path; true when it went. */
  using RemoveFunction = std::function<bool( const QString& path )>;
  /** @brief Puts a file's bytes, or a folder's names, on the disk (DiskSync); true when done. */
  using SyncFunction = std::function<bool( const QString& path, bool is_folder )>;

  /**
   * @param data_folder The data folder restored into; nothing of it may be open.
   * @param file_path The `.beebackup` to restore.
   */
  BackupRestore( const QString& data_folder, const QString& file_path );
  /** @brief Wipes the secrets held and sweeps the copies left. */
  ~BackupRestore();

  BackupRestore( const BackupRestore& ) = delete;
  BackupRestore& operator=( const BackupRestore& ) = delete;

  /** @brief Tests only: the free space; DiskSpace::availableBytes() otherwise. */
  void setFreeSpace( FreeSpace free_space );

  /** @brief Opens the file and reads its header: Damaged (not a backup, or unreadable) or NewerBuild when it cannot be restored. */
  [[nodiscard]] BackupRestoreResult readHeader();

  /** @return True when the header says the file is sealed: unpack() needs its password. */
  [[nodiscard]] bool isSealed() const noexcept;

  /**
   * @brief Step (a): the whole file read and checked, its entries copied into `backup-copies/`; nothing in the data folder moved.
   * @param password The file's password, moved in and wiped once the key is derived; ignored for an unsealed file.
   * @return Done; WrongPassword (call again with another); or Damaged, NewerBuild, NotEnoughSpace (neededBytes()), FailedNothingMoved -- final, the copies swept.
   */
  [[nodiscard]] BackupRestoreResult unpack( QString&& password );

  /** @return For NotEnoughSpace: the whole amount needed on the data folder's volume. */
  [[nodiscard]] inline qint64 neededBytes() const noexcept { return m_neededBytes; }

  /** @return After unpack()'s Done: the kinds copied into `backup-copies/` -- the main database always, the others when the file holds them. */
  [[nodiscard]] inline const QList<BackupEntryKind>& copiedKinds() const noexcept { return m_copiedKinds; }

  /** @return After unpack()'s Done: true when the file holds the settings that travel. */
  [[nodiscard]] inline bool hasSettings() const noexcept { return m_hasSettings; }

  /** @return After unpack()'s Done: the settings that travel, as the backup's person had them (none of a Never key). */
  [[nodiscard]] inline const QVariantMap& settings() const noexcept { return m_settings; }

  /** @return After unpack()'s Done: the secrets that travel; wiped with this object. */
  [[nodiscard]] inline const BackupSecretsPayload& secrets() const noexcept { return m_secrets; }

  /** @brief Tests only: how a file is moved in (b) and (c); QFile::rename() otherwise. */
  void setRename( SetAside::RenameFunction rename );

  /** @brief Tests only: how the put-back of a failed (c) removes a file; QFile::remove() otherwise. */
  void setRemove( RemoveFunction remove );

  /** @brief Tests only: how a file or a folder is synced; DiskSync otherwise. */
  void setSync( SyncFunction sync );

  /**
   * @brief Steps (b) and (c), after unpack()'s Done: the live data set aside, the backup's put in place.
   * @param live_settings The data folder's `beebeep6.ini`, as the run opened it: copied at (b), the travelling keys applied at (c).
   * @param store The data folder's `beebeep.secrets`, loaded under this computer's master: copied at (b), written at (c).
   * @param when The set-aside entry's moment.
   * @return Done, the marker removed; Failed, everything put back and the marker left "undone" (when that too failed, as it was: the next start tries again);
   *         FailedNothingMoved, refused before the marker was written -- nothing moved, nothing for the next start to do.
   */
  [[nodiscard]] BackupRestoreResult install( QSettings& live_settings, EncryptedFileSecretStore& store, const QDateTime& when );

  /** @brief What putBack() found. */
  enum class Recovery
  {
    NothingToDo, /**< No marker: no restore was under way. */
    PutBack,     /**< A restore was under way or failed: the data folder is as it was before it, the marker removed. Say so. */
    Failed       /**< A file could not go back: the marker is kept, the data folder must not be used this run. */
  };

  /**
   * @brief Puts back what a restore that did not finish left: at every start, before anything reads the data folder.
   *
   * Removes what (c) put in place where (b) set nothing aside (with any
   * journal), renames every file still in the set-aside entry back over its
   * live name (a copy over its live file, the old over what (c) put there),
   * removes the entry and the marker. **Decided by the marker and the
   * entry alone**: the marker names every file (b) put in the entry, so one
   * no longer there is back already and is left alone. Stopped anywhere --
   * a crash, a rename or a removal refused -- and run again, it does what is
   * left and nothing twice.
   * The data folder is synced before the marker goes, and after.
   * @param data_folder The data folder whose marker and set-aside entry are read, and whose files are put back.
   * @param rename, remove, sync Tests only: QFile::rename(), QFile::remove() and DiskSync otherwise.
   */
  [[nodiscard]] static Recovery putBack( const QString& data_folder, const SetAside::RenameFunction& rename = {}, const RemoveFunction& remove = {},
                                         const SyncFunction& sync = {} );

  /** @return The marker's path in data_folder. */
  [[nodiscard]] static QString markerPath( const QString& data_folder );

private:
  [[nodiscard]] BackupRestoreResult readEntries();
  [[nodiscard]] BackupRestoreResult streamInto( BackupEntryKind kind );
  [[nodiscard]] BackupRestoreResult readWhole( quint64 length, QByteArray* content );
  [[nodiscard]] BackupRestoreResult decodeKeys();
  [[nodiscard]] BackupRestoreResult checkCopies();
  [[nodiscard]] BackupRestoreResult checkDatabase( BackupEntryKind kind );
  BackupRestoreResult refuse( BackupRestoreResult result );
  BackupRestoreResult undo( QSettings& live_settings );

  QString m_dataFolder;
  QFile m_file;
  FreeSpace m_freeSpace;
  std::unique_ptr<BackupFileReader> mp_reader;
  bool m_headerRead = false;
  bool m_final = false;               /**< unpack() ended for good: its result is m_finalResult. */
  BackupRestoreResult m_finalResult = BackupRestoreResult::Failed;
  qint64 m_neededBytes = 0;
  QList<BackupEntryKind> m_copiedKinds;
  bool m_copiesMade = false;
  QByteArray m_settingsBytes;
  QByteArray m_secretsBytes;          /**< The secrets' entry as read: wiped once decoded. */
  bool m_hasSettings = false;
  QVariantMap m_settings;
  BackupSecretsPayload m_secrets;
  SetAside::RenameFunction m_rename;
  RemoveFunction m_remove;
  SyncFunction m_sync;
};

#endif // MM_BACKUPRESTORE_H
