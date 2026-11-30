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

#ifndef MM_DATABASECIPHER_H
#define MM_DATABASECIPHER_H

#include "DatabaseSealContext.h"
#include "SecurityManager.h"

#include <QByteArray>

/**
 * @class DatabaseCipher
 * @brief Application-level at-rest encryption for database content: one password + one per-file salt, used for every encrypt/decrypt.
 *
 * **Deliberately knows nothing about SQL or any database engine**: it only
 * turns plaintext into an opaque blob a caller binds into a binary column,
 * and back. Where the salt and the canary are stored, and what to do when
 * a password is wrong, stay the owning database class's decisions
 * (DatabaseMain, DatabaseCache). Depends only on Qt and SecurityManager,
 * so a future server can reuse it unchanged.
 *
 * **Every value is bound to its place** (DatabaseSealContext): the caller
 * says where the value is stored, and a value read from another place --
 * moved or swapped by someone who can write the file but holds no key --
 * fails as a wrong password would. The context's format byte is read back
 * from the blob (SecurityManager::databaseContextFormatOf()); this build
 * reads DatabaseSealContext::c_format only.
 *
 * **Deliberately a thin wrapper over SecurityManager::encryptForDatabase()/
 * decryptForDatabase()**, never a different scheme. The owned SecurityManager's
 * derived-key cache is what keeps per-row encryption fast, so one instance
 * is meant to live as long as its open database file.
 */
class DatabaseCipher
{
public:
  DatabaseCipher() = default;

  DatabaseCipher( const DatabaseCipher& ) = delete;
  DatabaseCipher& operator=( const DatabaseCipher& ) = delete;
  DatabaseCipher( DatabaseCipher&& ) = delete;
  DatabaseCipher& operator=( DatabaseCipher&& ) = delete;

  /**
   * @brief Mints a fresh random salt for a brand-new database file.
   * @return SecurityManager::c_saltSize random bytes.
   */
  [[nodiscard]] static QByteArray generateSalt();

  /**
   * @brief Checks that a salt read back from storage has the only size encryption accepts.
   * @return True if salt is exactly SecurityManager::c_saltSize bytes.
   */
  [[nodiscard]] static bool isValidSalt( const QByteArray& salt ) noexcept;

  /**
   * @brief Sets the password and salt every later encrypt()/decrypt() uses.
   * @param password Must not be empty.
   * @param salt Must satisfy isValidSalt().
   */
  void setKey( const QByteArray& password, const QByteArray& salt );

  /** @brief Forgets the password and salt, e.g. after a failed canary check. */
  void clearKey() noexcept;

  /** @brief True once setKey() has been called with a usable password and salt. */
  [[nodiscard]] bool hasKey() const noexcept;

  /**
   * @brief Encrypts plaintext under the current key, bound to the place it is stored.
   * @param plaintext The value to store.
   * @param context Where the value goes: its table, column and row.
   * @return The encrypted blob; empty if there is no key or encryption failed.
   */
  [[nodiscard]] QByteArray encrypt( const QByteArray& plaintext, const DatabaseSealContext& context ) const;

  /**
   * @brief Decrypts a blob produced by encrypt() for the same place.
   * @param encrypted The blob as it was read from the database.
   * @param context Where the value was read from, built as the writer built it.
   * @return The plaintext; a null QByteArray if there is no key, the password is wrong, the blob is corrupted or it was stored for another place.
   */
  [[nodiscard]] QByteArray decrypt( const QByteArray& encrypted, const DatabaseSealContext& context ) const;

  /**
   * @brief Encrypts the fixed canary plaintext, for a database to store once and check on every later open.
   * @return The canary blob; empty on failure.
   */
  [[nodiscard]] QByteArray makeCanary() const;

  /**
   * @brief Checks whether the current key opens a stored canary.
   * @return True only if canary_blob decrypts to exactly the canary plaintext -- the signal that the password is right.
   */
  [[nodiscard]] bool opensCanary( const QByteArray& canary_blob ) const;

private:
  SecurityManager m_securityManager;
  QByteArray m_password;
  QByteArray m_salt;
};

#endif // MM_DATABASECIPHER_H
