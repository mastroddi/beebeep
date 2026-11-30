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

#ifndef MM_ENCRYPTEDFILESECRETSTORE_H
#define MM_ENCRYPTEDFILESECRETSTORE_H

#include "SecretStoreInterface.h"
#include "SecurityManager.h"

#include <QByteArray>
#include <QMap>
#include <QString>

/**
 * @class EncryptedFileSecretStore
 * @brief SecretStoreInterface backed by one encrypted file next to the settings, unlocked by a master secret the admin supplies (`--secret-file`).
 *
 * The third backend beside QtKeychainSecretStore and
 * QSettingsSecretStore, for a machine with no usable OS keyring -- a
 * Linux server, a macOS launchd daemon -- where the fallback would
 * otherwise write the database password, the E2E identity key and the
 * network password in cleartext next to the encrypted database, so that
 * copying the data folder copies the keys too.
 *
 * **Two files, deliberately**: the *master secret file* is the admin's,
 * named by `--secret-file`, only ever read (from `LoadCredential=`, a
 * TPM-sealed `systemd-creds` blob, a 0600 file); the *store* is
 * `beebeep.secrets` in the data folder, written by BeeBEEP, its location
 * derived and never an option.
 *
 * **The whole store is rewritten on every write()**: writes are rare (first
 * run, a password set, a rotation), so read-modify-write of a map a few
 * hundred bytes long is the simple and safe choice, and read() is served
 * from memory.
 *
 * **load() is called once by the bootstrap, never lazily**: if the
 * store exists but does not decrypt, no read() may ever answer
 * NotFound, or DatabasePasswordStore::loadOrCreate() would mint a
 * fresh password and orphan the database. Until a successful load(),
 * and after a failed one, every operation answers AccessDenied --
 * never NotFound.
 */
class EncryptedFileSecretStore : public SecretStoreInterface
{
public:
  /**
   * @brief What load() found.
   */
  enum class LoadResult
  {
    Loaded,      /**< The store existed and decrypted: its secrets are available. */
    Created,     /**< No store file yet (a first run): an empty store, ready to be written. */
    WrongSecret, /**< The store exists but the master secret does not decrypt it. */
    IoError,     /**< The store exists but could not be read, or decrypted to something unusable (truncated, wrong format). */
    NewerBuild,  /**< The store's header is ours but of a later BeeBEEP (a version, KDF, cipher or cost this build does not know): never decrypted, never touched. */
    Damaged      /**< The store's header is no BeeBEEP's (the magic, a lowered version, a zero cost, cut short): never decrypted, never touched -- not the wrong secret. */
  };

  /**
   * @brief Constructs the store; nothing is read until load() runs.
   * @param store_file_path Where the encrypted store lives, e.g. "<data folder>/beebeep.secrets".
   * @param master_secret The raw bytes that encrypt it -- kept for the process lifetime, since later writes need them.
   * @param security_manager Does the actual work (Argon2id, AES-256-GCM; a store an earlier build sealed with PBKDF2 is read, then sealed again with Argon2id); must outlive this object.
   */
  EncryptedFileSecretStore( const QString& store_file_path, const QByteArray& master_secret, const SecurityManager& security_manager );

  EncryptedFileSecretStore( const EncryptedFileSecretStore& ) = delete;
  EncryptedFileSecretStore& operator=( const EncryptedFileSecretStore& ) = delete;

  /**
   * @brief Reads and decrypts the store into memory, or notes that there is not one yet.
   *
   * The caller treats WrongSecret/IoError/NewerBuild as fatal for the run:
   * carrying on would look like an empty store and mint fresh secrets over
   * the existing database. **The header is classified before any
   * decryption**: a store a later BeeBEEP sealed is NewerBuild, never
   * WrongSecret, so nobody sets it aside as unreadable. The inner format
   * grows as every payload does: a later version's map is read and its
   * trailing bytes kept, written back as they came at the next save().
   */
  [[nodiscard]] LoadResult load();

  /**
   * @brief Whether the store at @p store_file_path was sealed by a later BeeBEEP, read from its header alone, with no key.
   *
   * What a caller asks before anything that would set the file aside or make a master secret: such a file is left as it is.
   */
  [[nodiscard]] static bool isNewerBuild( const QString& store_file_path );

  /**
   * @brief Whether the store at @p store_file_path holds bytes whose header is no BeeBEEP's, read from its header alone, with no key.
   *
   * **Deliberately not the wrong secret**: that sets the file aside and a
   * new identity is made with no question; a damaged header says nothing
   * about the key, and the rest of the file may be good. An empty file is
   * not damaged: nothing was ever written in it.
   */
  [[nodiscard]] static bool isDamaged( const QString& store_file_path );

  /** @brief Whether load() succeeded (Loaded or Created); every operation answers AccessDenied until then. */
  [[nodiscard]] inline bool isLoaded() const noexcept;

  [[nodiscard]] Result read( const QString& key, QByteArray& out_value ) const override;

  /**
   * @brief Every secret held, key to value: what a backup carries.
   *
   * **Deliberately not on SecretStoreInterface**, which stays narrow: only
   * this store can be listed, and only the backup lists it. The values are
   * the caller's to wipe once used (SecretBytes::wipe()).
   * @param out_entries Set to every entry; left as it was unless Ok.
   * @return Ok, or AccessDenied before load() succeeded.
   */
  [[nodiscard]] Result entries( QMap<QString, QByteArray>& out_entries ) const;
  Result write( const QString& key, const QByteArray& value ) override;
  Result remove( const QString& key ) override;

  /**
   * @brief Stores every entry of secrets in one save, all or none; an entry it does not name is kept.
   *
   * **Deliberately not on SecretStoreInterface**, as entries(): only a restore writes a whole map, and only into this
   * store. write() saves the whole file once per key; a backup's dozen secrets would be a dozen Argon2id runs and a
   * crash between two would leave half of them.
   * @return Ok; AccessDenied before load() succeeded or when the file cannot be saved, the store then as it was.
   */
  Result writeAll( const QMap<QString, QByteArray>& secrets );

  /**
   * @brief The exact size of the plaintext save() encrypts for secrets and a trailing part of trailing_bytes.
   *
   * save() reserves it before writing, so the buffer that holds every secret in clear is one block, never grown: a
   * grown buffer frees its earlier block with the secrets in it and no cleanse.
   */
  [[nodiscard]] static qsizetype plaintextBytes( const QMap<QString, QByteArray>& secrets, qsizetype trailing_bytes ) noexcept;

private:
  /** @brief Encrypts the whole map and replaces the store file atomically, owner-only. */
  [[nodiscard]] bool save() const;

  QString m_storeFilePath;
  QByteArray m_masterSecret;
  const SecurityManager& m_securityManager;
  QMap<QString, QByteArray> m_secrets;
  quint8 m_formatVersion; /**< The inner format as read: a later build's stays a later build's at the next save(). */
  QByteArray m_trailingBytes; /**< What a later inner format appended after the map, written back unread. */
  bool m_loaded = false;

};

inline bool EncryptedFileSecretStore::isLoaded() const noexcept { return m_loaded; }

#endif // MM_ENCRYPTEDFILESECRETSTORE_H
