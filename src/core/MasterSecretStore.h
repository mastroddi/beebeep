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

#ifndef MM_MASTERSECRETSTORE_H
#define MM_MASTERSECRETSTORE_H

#include "DefaultFolderIdentityKeeper.h"
#include "EncryptedFileSecretStore.h"
#include "SecretStoreInterface.h"

#include <QString>

#include <memory>

class SecurityManager;

/**
 * @class MasterSecretStore
 * @brief A data folder's secrets without --secret-file: `beebeep.secrets`, unlocked by the one master secret the OS keyring keeps.
 *
 * **Why one entry**: the Apple keychain asks once per entry for every
 * differently signed build, and a person-chosen recovery password can only
 * unlock one thing. With no keyring at all the settings file (owner-only)
 * keeps the master secret, and only it -- a later run with a keyring moves
 * it there. A refused keyring leaves a store that refuses every read, so
 * nothing is minted over secrets that exist, and so does a machine where
 * neither can keep the master: **no secret is ever kept per entry or in
 * the clear**. A `beebeep.secrets` with no master, or that the master
 * cannot unlock, is set aside (renamed, never deleted) and a new one made.
 * **One a later BeeBEEP sealed is never set aside**: told by its header
 * before the keyring is asked anything, it leaves a store that refuses
 * every operation and secretsNewer() true, and the file as it was.
 *
 * **A portable copy never asks the keyring** (Folder::Portable): its
 * master secret is kept in its own settings file, beside its data, so the
 * folder opens on any computer it is carried to and leaves nothing on one
 * -- whoever copies the folder can read everything, which the person is
 * told once. Who wants the key in the keyring installs BeeBEEP.
 *
 * The keyring and the settings stores are the caller's (CoreBootstrap
 * makes the platform's, a test its fakes) and outlive this object.
 */
class MasterSecretStore
{
public:
  /**
   * @brief What kind of data folder open() opens, and so where its master secret and its identity are kept.
   *
   * - Default: the platform's default folder -- the master in the OS keyring, the folder's identity kept beside it
   *   (takeIdentityKeeper()).
   * - Chosen: a folder named by `--data-folder` or a policy's `DataFolder/Path` -- the master in the OS keyring, the
   *   identity in the folder's settings.
   * - Portable: the `beebeep-data` beside a writable executable -- the master in the folder's own settings file and
   *   the identity there too; the OS keyring is never read nor written.
   *
   * Without a keyring at all (a Linux server) Default and Chosen keep the master in the settings file as Portable does.
   */
  enum class Folder
  {
    Default,
    Chosen,
    Portable
  };

  /**
   * @param keyring The OS keyring; referenced, never owned.
   * @param settings The settings file's store, for a machine with no keyring; referenced, never owned.
   * @param security_manager What encrypts `beebeep.secrets`; referenced.
   */
  MasterSecretStore( SecretStoreInterface& keyring, SecretStoreInterface& settings, SecurityManager& security_manager );

  MasterSecretStore( const MasterSecretStore& ) = delete;
  MasterSecretStore& operator=( const MasterSecretStore& ) = delete;

  /**
   * @brief Opens data_folder's `beebeep.secrets` with the master secret, made the first time.
   * @param data_folder The data folder.
   * @param folder What kind of folder it is (Folder): where the master secret is looked for and kept.
   * @param accept_new_keys The person's answer "Start with new keys" (`--accept-new-keys`): a store that does not open
   * with this computer's master is set aside and a new one made. False: it is left as it is (keyMissing()).
   * @return False when the process must exit without touching the database: a store that could be neither read nor set aside.
   */
  [[nodiscard]] bool open( const QString& data_folder, Folder folder, bool accept_new_keys = false );

  /** @brief The store CoreServices uses once open() said true: `beebeep.secrets`, or one that refuses every operation. */
  [[nodiscard]] SecretStoreInterface* store() noexcept;
  /** @brief Whether store() writes `beebeep.secrets`, a loaded store; false for one the keyring refused. */
  [[nodiscard]] bool isFile() const noexcept;
  /** @brief Whether the master secret that unlocks store() is kept in the settings file, beside the data: a portable copy's, or a machine without a keyring. */
  [[nodiscard]] inline bool isMasterInSettingsFile() const noexcept;
  /** @brief Whether open() found a `beebeep.secrets` a later BeeBEEP sealed: store() refuses everything and the database stays closed. */
  [[nodiscard]] inline bool secretsNewer() const noexcept;

  /** @brief Whether open() met a beebeep.secrets whose header is no BeeBEEP's: the store refuses every operation, the file as it was. */
  [[nodiscard]] inline bool secretsDamaged() const noexcept;

  /** @brief Whether open() met a master secret this build cannot read (the keyring's or the settings file's): the store refuses every operation, and nothing is written into the data folder this run. */
  [[nodiscard]] inline bool masterUnreadable() const noexcept;

  /**
   * @brief Whether open() met a beebeep.secrets that does not open with this computer's master (or with none): the store
   * refuses every operation, and nothing was set aside, minted or written -- the person answers first.
   */
  [[nodiscard]] inline bool keyMissing() const noexcept;

  /** @brief The default folder's identity keeper, once: null for any other folder or with no keyring. */
  [[nodiscard]] std::unique_ptr<DefaultFolderIdentityKeeper> takeIdentityKeeper();

private:
  SecretStoreInterface& m_keyring;
  SecretStoreInterface& m_settings;
  SecurityManager& m_securityManager;
  std::unique_ptr<EncryptedFileSecretStore> mp_fileStore;
  std::unique_ptr<DefaultFolderIdentityKeeper> mp_identityKeeper;
  SecretStoreInterface* mp_store = nullptr;
  bool m_isFile = false;
  bool m_isMasterInSettingsFile = false;
  bool m_secretsNewer = false;
  bool m_secretsDamaged = false;
  bool m_masterUnreadable = false;
  bool m_keyMissing = false;
};

inline bool MasterSecretStore::isMasterInSettingsFile() const noexcept { return m_isMasterInSettingsFile; }
inline bool MasterSecretStore::secretsNewer() const noexcept { return m_secretsNewer; }
inline bool MasterSecretStore::secretsDamaged() const noexcept { return m_secretsDamaged; }
inline bool MasterSecretStore::masterUnreadable() const noexcept { return m_masterUnreadable; }
inline bool MasterSecretStore::keyMissing() const noexcept { return m_keyMissing; }

#endif // MM_MASTERSECRETSTORE_H
