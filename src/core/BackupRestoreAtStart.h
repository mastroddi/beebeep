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

#ifndef MM_BACKUPRESTOREATSTART_H
#define MM_BACKUPRESTOREATSTART_H

#include "BackupRestore.h"
#include "BackupRestoreResult.h"

#include <QString>

#include <optional>

class EncryptedFileSecretStore;
class QSettings;

/**
 * @class BackupRestoreAtStart
 * @brief The road of `--restore-backup` at a start: the file read, the password asked or taken, the restore made, and what the start does next.
 *
 * Runs on Core's thread after the secret store is loaded and the copies'
 * folder swept, before any service opens a database. Every entry point
 * only reads a file's header and starts BeeBEEP again with the option:
 * **the file is read whole only here**, and the restored data is read
 * only by a start that never held the old one (Relaunch).
 *
 * - **Relaunch**: the restore was made, or it failed and everything was
 *   put back (the marker carries word of it to the next start): this
 *   start ends and BeeBEEP starts again without the restore's options.
 * - **Continue**: refused before anything moved (result(): Damaged,
 *   NewerBuild, WrongPassword from a password file, NotEnoughSpace,
 *   FailedNothingMoved for a refusal before the marker, in the unpacking
 *   or the install): this start goes on with the data as it was, and says
 *   why.
 * - **AskPassword**: a sealed file and no password yet; nothing read but
 *   the header. tryPassword() with the one the person types; result()
 *   is WrongPassword after a wrong one.
 */
class BackupRestoreAtStart
{
public:
  /** @brief What the start does next. */
  enum class Outcome
  {
    Relaunch,   /**< End this start and start again without the restore's options. */
    Continue,   /**< Go on with the data as it was; result() says why nothing was restored. */
    AskPassword /**< The file is sealed: ask its password (tryPassword()). */
  };

  /**
   * @param data_folder The data folder; nothing of it may be open.
   * @param file_path The `.beebackup` named by `--restore-backup`.
   * @param live_settings The data folder's `beebeep6.ini`, as the run opened it.
   * @param store The data folder's `beebeep.secrets`, loaded under this computer's master.
   */
  BackupRestoreAtStart( const QString& data_folder, const QString& file_path, QSettings& live_settings, EncryptedFileSecretStore& store );

  /**
   * @brief Reads the header and, with a password or an unsealed file, restores.
   * @param password The password file's, moved in and wiped; std::nullopt when none was given.
   */
  [[nodiscard]] Outcome begin( std::optional<QString> password );

  /** @brief After AskPassword: the password the person typed, moved in and wiped. AskPassword again when it is not the file's. */
  [[nodiscard]] Outcome tryPassword( QString&& password );

  /** @return Why nothing was restored (Continue, FailedNothingMoved among them), Done or Failed (Relaunch), WrongPassword after a wrong typed one (AskPassword). */
  [[nodiscard]] inline BackupRestoreResult result() const noexcept { return m_result; }

  /** @return For NotEnoughSpace: the whole amount needed on the data folder's volume. */
  [[nodiscard]] inline qint64 neededBytes() const noexcept { return m_restore.neededBytes(); }

  /** @brief Tests only: the free space and the renames of the restore. */
  [[nodiscard]] inline BackupRestore& restoreForTesting() noexcept { return m_restore; }


private:
  [[nodiscard]] Outcome unpackAndInstall( QString&& password, bool typed );

  BackupRestore m_restore;
  QSettings& m_liveSettings;
  EncryptedFileSecretStore& m_store;
  BackupRestoreResult m_result = BackupRestoreResult::Done;
};

#endif // MM_BACKUPRESTOREATSTART_H
