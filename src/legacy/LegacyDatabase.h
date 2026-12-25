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

#ifndef MM_LEGACYDATABASE_H
#define MM_LEGACYDATABASE_H

#include "DatabaseCipher.h"
#include "DatabaseConnection.h"
#include "KnownAddress.h"
#include "LegacyFileTransferRecord.h"
#include "LegacyGroupRecord.h"
#include "LegacyUserRecord.h"

#include <QByteArray>
#include <QList>
#include <QSet>
#include <QString>
#include <QUuid>

#include <optional>

/**
 * @class LegacyDatabase
 * @brief Owns `beelegacy.db`, the SQLite file holding everything that exists only to talk to the old BeeBEEP 5.x generation.
 *
 * **Deliberately a separate file, not tables in `beebeep.db`**: everything
 * legacy stays in `src/legacy/` and in one file, so the bridge's sunset
 * deletes both and the main schema never learns about the old generation.
 * Same shape as DatabaseCache: composed DatabaseConnection and
 * DatabaseCipher, its own salt in `legacy_meta`, the installation's database
 * password, lookup columns in clear and the rest in an encrypted `payload`
 * BLOB.
 *
 * **No canary: a row that no longer decrypts is deleted when loaded**. It
 * only happens when `beebeep.db` was recreated under a new password while
 * this file stayed; a user row is relearned from the next HELLO or member
 * record, and the clear columns (groups, addresses) stay valid, so dropping
 * just the dead rows loses the least.
 *
 * Used from one thread only, the network thread, where LegacyManager opens it.
 */
class LegacyDatabase
{
public:
  LegacyDatabase();
  ~LegacyDatabase();

  LegacyDatabase( const LegacyDatabase& ) = delete;
  LegacyDatabase& operator=( const LegacyDatabase& ) = delete;
  LegacyDatabase( LegacyDatabase&& ) = delete;
  LegacyDatabase& operator=( LegacyDatabase&& ) = delete;

  /**
   * @brief Opens (creating if needed) beelegacy.db at db_path, initializing its schema and encryption salt.
   * @param db_path Path to the file (":memory:" for tests).
   * @param password The password beebeep.db was opened with.
   * @return True if the file opened and its schema initialized.
   */
  [[nodiscard]] bool open( const QString& db_path, const QByteArray& password );

  /** @brief Closes the underlying SQLite connection. */
  void close();

  /** @brief True between a successful open() and close(). */
  [[nodiscard]] bool isOpen() const;

  /** @return SQLite's `synchronous` level on this file's connection (1 is NORMAL, 2 FULL); -1 while closed. */
  [[nodiscard]] int synchronousLevel() const;

  /**
   * @brief Writes a consistent copy of the whole file to target_path, a file that does not exist yet -- DatabaseConnection::snapshotInto(): the backup's copy.
   * @return True when the whole copy is written; false when closed, target_path exists or the copy failed.
   */
  [[nodiscard]] bool snapshotInto( const QString& target_path );

  // Users

  /**
   * @brief Loads every stored user, deleting the rows whose payload no longer decrypts (see the class comment).
   * @param earlier_rows When set, gets the uuids of the rows last written by a version that bound none to an installation: 6.0.0, a downgrade included.
   * @return The readable rows; empty on a closed database or a failed query.
   */
  [[nodiscard]] QList<LegacyUserRecord> loadUsers( QSet<QUuid>* earlier_rows = nullptr );

  /**
   * @brief Inserts or replaces the row for record.uuid.
   * @return True if the row was written; false on a null uuid, too little free disk space or a write failure.
   */
  [[nodiscard]] bool saveUser( const LegacyUserRecord& record );

  /** @brief The lists of uuids saveUsers() replaces in the same transaction as the rows; one not set stays as it is. */
  struct UuidLists
  {
    std::optional<QSet<QUuid>> sharedAccounts; ///< See loadSharedAccounts().
    std::optional<QSet<QUuid>> leftToNobody;   ///< See loadLeftToNobody().
  };

  /**
   * @brief Writes records and deletes the rows of removed in one transaction: a peer's whole member list is one write.
   * @return True if every row and list was written and deleted; false, and nothing changed, otherwise.
   */
  [[nodiscard]] bool saveUsers( const QList<LegacyUserRecord>& records, const QList<QUuid>& removed, const UuidLists& lists );
  [[nodiscard]] bool saveUsers( const QList<LegacyUserRecord>& records, const QList<QUuid>& removed ) { return saveUsers( records, removed, UuidLists() ); }

  /**
   * @brief The accounts more than one installation uses, by the uuid each account derives; empty when never written.
   * @return std::nullopt when it could not be read, or is in a form this build does not know: **nothing is known then, and nothing is written over it**.
   */
  [[nodiscard]] std::optional<QSet<QUuid>> loadSharedAccounts();

  /** @brief The rows found belonging to nobody (LegacyDirectory::leftToNobody()) that the application may not have dealt with: kept until an orderly close. As loadSharedAccounts() otherwise. */
  [[nodiscard]] std::optional<QSet<QUuid>> loadLeftToNobody();

  // Groups

  /** @return Every stored group; empty on a closed database or a failed query. */
  [[nodiscard]] QList<LegacyGroupRecord> loadGroups();

  /**
   * @brief Inserts or replaces the row for record.uuid; an older row with the same privateId is replaced too.
   * @return True if the row was written; false on a null uuid, an empty privateId, too little free disk space or a write failure.
   */
  [[nodiscard]] bool saveGroup( const LegacyGroupRecord& record );

  // Addresses

  /** @return Every stored address of an old peer; empty on a closed database or a failed query. */
  [[nodiscard]] QList<KnownAddress> loadAddresses();

  /**
   * @brief Inserts or replaces the row for (userUuid, host, port).
   * @return True if the row was written; false on a null uuid, an address that cannot be dialed, too little free disk space or a write failure.
   */
  [[nodiscard]] bool saveAddress( const KnownAddress& address );

  /**
   * @brief Deletes every row at network_address, whichever user it was saved for.
   * @return True if the statement ran, including when there was no such row.
   */
  [[nodiscard]] bool removeAddress( const NetworkAddress& network_address );

  // File transfers

  /**
   * @brief Every persisted legacy file transfer; a row whose payload no longer decrypts is deleted, as for users.
   * @return Empty when the database is closed.
   */
  [[nodiscard]] QList<LegacyFileTransferRecord> loadFileTransfers();

  /**
   * @brief Inserts or replaces record by its key (message id, peer uuid, direction); the offer and the paths go in the encrypted payload.
   * @return False when the database is closed, the record is invalid, disk space is too low, or the write fails.
   */
  [[nodiscard]] bool saveFileTransfer( const LegacyFileTransferRecord& record );

  /** @brief Deletes the row with that key, if any; a missing row is not an error. */
  [[nodiscard]] bool removeFileTransfer( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction );

protected:
  /**
   * @brief This file's currently available disk space, in bytes; a protected virtual seam for tests, as in DatabaseCache.
   * @return DiskSpace::availableBytes() for this file's path; -1 if the file is not open.
   */
  [[nodiscard]] virtual qint64 availableBytesForOwnPath() const;

private:
  [[nodiscard]] std::optional<QSet<QUuid>> loadUuidList( const QString& key );
  [[nodiscard]] bool saveUuidList( const QString& key, const QSet<QUuid>& uuids );

  bool initializeSchema();
  bool loadOrCreateEncryptionSalt( QByteArray& out_salt );
  bool hasRoomToWrite() const;

  DatabaseConnection m_connection;
  DatabaseCipher m_cipher;
};

#endif // MM_LEGACYDATABASE_H
