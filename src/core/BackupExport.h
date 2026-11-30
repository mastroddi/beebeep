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

#ifndef MM_BACKUPEXPORT_H
#define MM_BACKUPEXPORT_H

#include "BackupExportResult.h"

#include <QMap>
#include <QObject>
#include <QStringList>
#include <QVariantMap>

#include <atomic>
#include <functional>
#include <memory>

class QThread;

/**
 * @class BackupExport
 * @brief Makes one `.beebackup`: the databases copied where they live, then streamed into the file on a thread of its own.
 *
 * Lives on the thread that starts it (Core's) and never holds it: each step
 * is posted and its end comes back queued.
 * 1. The copies' folder made (BackupCopies, its leftovers swept) and the
 *    free space checked: the databases' size on the data folder's volume,
 *    the same again with the avatar on the target's, the two summed when
 *    they are one volume. Too little: NotEnoughSpace, nothing written.
 * 2. setDatabaseCopy()'s function copies `beebeep.db` and `beecache.db` (on
 *    the database thread), then setLegacyCopy()'s copies `beelegacy.db` (on
 *    the network thread); each calls back from wherever it ran.
 * 3. **Only then** setTakeKeys()'s function gives the travelling settings
 *    and the secrets: the copies are the moment, and a secret newer than
 *    them is harmless where a row naming a secret the file lacks is not.
 * 4. A thread made for this export alone streams Info, the copies (each
 *    deleted once its entry is written), the avatar, the settings and the
 *    secrets into a QSaveFile beside the target, renamed at the end; it
 *    ends with the export.
 *
 * **Cancel** is read between chunks; during a copy it waits for the copy's
 * end, since SQLite's VACUUM INTO cannot be interrupted through Qt's
 * driver. **stopAndWait()** is the teardown's: before the database and
 * network threads stop, so no copy is posted to a thread about to go.
 * The password and the secrets are wiped once derived or written, and named
 * in no log, progress or result -- the buffers this object holds: a copy
 * the caller kept, or the secret store's own map, are theirs.
 *
 * **The copies' callbacks run on another thread** and read a QPointer to
 * this object there: safe because the owner (ServiceHost) destroys it only
 * after the database and network threads it posts to are joined, so no
 * callback runs while the destructor does; a callback of an export that
 * already ended finds another generation and does nothing.
 */
class BackupExport : public QObject
{
  Q_OBJECT

public:
  /** @brief The step progress() reports. */
  enum class Step
  {
    Copying, /**< The databases are copied: no percentage. */
    Writing  /**< The file is written: a percentage of the bytes. */
  };
  Q_ENUM( Step )

  /** @brief What one export needs. */
  struct Request
  {
    QString targetPath;          /**< The `.beebackup` to write; replaced only at the end. */
    QString password;            /**< Blank: the file is not sealed. Moved in by start(); the export wipes the buffer it holds once the key is derived, the only one when the caller moved from its sole copy. */
    QString dataFolder;          /**< Where `backup-copies/` goes. */
    QStringList liveDatabases;   /**< The live files whose size the copies need (each with its -wal). */
    QString avatarPath;          /**< The profile's picture; empty or missing: none. */
    qint64 createdUtcSeconds = 0; /**< The Info entry's moment. */
    QString applicationVersion;  /**< The Info entry's writer. */
    bool dataFolderReadOnly = false; /**< This run writes nothing into the data folder (or its database did not open): start() refuses. */
  };

  /** @brief Copies the two databases into the two paths; calls done( copied, cache_copied ) once, from any thread. */
  using DatabaseCopy = std::function<void( const QString& main_target, const QString& cache_target, std::function<void( bool copied, bool cache_copied )> done )>;
  /** @brief Copies `beelegacy.db` into the path; calls done( copied ) once, from any thread (false: nothing to copy). */
  using LegacyCopy = std::function<void( const QString& target, std::function<void( bool copied )> done )>;
  /** @brief Fills the travelling settings and the secrets on this object's thread; false when they cannot be read. */
  using TakeKeys = std::function<bool( QVariantMap* settings, QMap<QString, QByteArray>* secrets )>;
  /** @brief The bytes free on the volume of a path; -1 when unknown. */
  using FreeSpace = std::function<qint64( const QString& path )>;

  explicit BackupExport( QObject* parent = nullptr );
  ~BackupExport() override;

  void setDatabaseCopy( DatabaseCopy copy );
  void setLegacyCopy( LegacyCopy copy );
  void setTakeKeys( TakeKeys take );
  /** @brief Tests only: the free space; DiskSpace::availableBytes() otherwise. */
  void setFreeSpace( FreeSpace free_space );

  /** @return True while an export runs. */
  [[nodiscard]] inline bool isRunning() const noexcept { return m_running; }

  /**
   * @brief Starts an export; finished() follows when it returns true, and only then.
   *
   * **A refusal is the return, never a signal**: a listener of finished()
   * hears only the end of the export it started.
   * @param request What to write, moved in.
   * @return False, with nothing started, nothing written and no signal, when an export already runs, the data folder is read-only for this run, or the copy and keys functions were not set.
   */
  [[nodiscard]] bool start( Request&& request );

  /** @brief Asks the running export to stop: finished( Cancelled ) when it has. */
  void cancel() noexcept;

  /** @brief The teardown's: cancels, waits for the writing thread, removes what it can; no finished() after. */
  void stopAndWait();

signals:
  /** @brief Where the export is; percent -1 while it cannot say. */
  void progress( BackupExport::Step step, int percent );
  /** @brief The end: needed_bytes is the whole amount on the volume that lacks it, for NotEnoughSpace. */
  void finished( BackupExportResult result, qint64 needed_bytes );

private:
  struct Shared;

  void onDatabasesCopied( bool copied, bool cache_copied );
  void onLegacyCopied( bool copied );
  void onWritten();
  void finish( BackupExportResult result, qint64 needed_bytes = 0 );
  [[nodiscard]] qint64 neededOnTarget() const;

  DatabaseCopy m_databaseCopy;
  LegacyCopy m_legacyCopy;
  TakeKeys m_takeKeys;
  FreeSpace m_freeSpace;

  bool m_running = false;
  Request m_request;
  std::shared_ptr<Shared> mp_shared; /**< What the writing thread shares with this object: the cancel flag, its progress and its result. */
  QThread* mp_writer = nullptr;      /**< The writing thread, made for one export; deleted at its end. */
  bool m_cacheCopied = false;
  bool m_legacyCopied = false;
  quint64 m_generation = 0;         /**< Bumped by each export's end: a late callback of an earlier one is ignored. */
};

#endif // MM_BACKUPEXPORT_H
