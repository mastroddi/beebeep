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

#ifndef MM_BACKUPFILEWRITER_H
#define MM_BACKUPFILEWRITER_H

#include "BackupEntryKind.h"

#include <QByteArray>
#include <QCryptographicHash>
#include <QString>

#include <memory>

class BackupChunkSeal;
class BackupInfoPayload;
class QIODevice;

/**
 * @class BackupFileWriter
 * @brief Writes a `.beebackup` file to a device, entry by entry, holding at most one chunk in memory.
 *
 * begin() writes the header and the Info entry; each entry is
 * beginEntry(), write() as many times as its content needs, endEntry();
 * finish() writes the End entry. **An entry's length is given first** and
 * written exactly: the chunks' sizes follow from it, so they carry no
 * length of their own. With a password, every chunk is sealed
 * (BackupChunkSeal) under a key Argon2id derives from it; without one, the
 * End entry carries the SHA-256 of every byte before it. **Entry names
 * are this class's own** (BackupFileFormat::entryName()), never a caller's:
 * they travel in clear and carry nothing of the person.
 *
 * Any failure is final: every later call refuses, and the caller removes
 * the file.
 */
class BackupFileWriter
{
public:
  /** @param device Open for writing; not owned. */
  explicit BackupFileWriter( QIODevice* device );
  ~BackupFileWriter();

  BackupFileWriter( const BackupFileWriter& ) = delete;
  BackupFileWriter& operator=( const BackupFileWriter& ) = delete;

  /**
   * @brief The key derivation's salt and costs, in place of a random salt and the secrets' own costs: for the tests and their golden bytes. Before begin().
   */
  void setKeyDerivation( const QByteArray& salt, quint32 time_cost, quint32 memory_kib, quint32 lanes );

  /** @brief The chunk size, in place of BackupFileFormat::c_chunkBytes: for the tests. Before begin(). */
  void setChunkBytes( quint32 chunk_bytes );

  /**
   * @brief Writes the header and the Info entry.
   * @param password The person's password (BackupFileFormat::passwordBytes()); empty after the trim writes the file unsealed.
   * @param info The Info entry's content.
   * @return False when already begun or a write or the derivation failed.
   */
  [[nodiscard]] bool begin( const QString& password, const BackupInfoPayload& info );

  /** @brief True once begin() chose to seal. */
  [[nodiscard]] bool isSealed() const noexcept;

  /**
   * @brief Starts an entry whose content will be exactly length bytes.
   * @param kind Any kind but End and Info, which this class writes itself.
   * @param length The content's exact size in bytes, written in the entry's header: write() refuses past it, and the entry ends only once it is reached.
   * @return False outside begin()..finish(), inside another entry, or for End, Info or an unknown kind.
   */
  [[nodiscard]] bool beginEntry( BackupEntryKind kind, quint64 length );

  /** @brief Appends bytes to the current entry's content; false past its length or when a write failed. */
  [[nodiscard]] bool write( const QByteArray& bytes );

  /** @brief Ends the current entry; false unless exactly its length was written. */
  [[nodiscard]] bool endEntry();

  /** @brief Writes the End entry; false inside an entry or when a write failed. Nothing may follow. */
  [[nodiscard]] bool finish();

private:
  enum class State
  {
    NotBegun,
    Open,
    InEntry,
    Finished,
    Failed
  };

  bool fail();
  bool writeRaw( const QByteArray& bytes );
  bool startEntry( BackupEntryKind kind, quint64 length );
  bool flushChunk( bool last_chunk );

  QIODevice* mp_device;
  std::unique_ptr<BackupChunkSeal> mp_seal;
  QCryptographicHash m_digest{ QCryptographicHash::Sha256 };
  QByteArray m_salt;
  quint32 m_timeCost;
  quint32 m_memoryKib;
  quint32 m_lanes;
  quint32 m_chunkBytes;
  State m_state = State::NotBegun;
  quint32 m_entryIndex = 0;
  QByteArray m_entryHeader;
  quint64 m_entryLength = 0;
  quint64 m_entryWritten = 0;
  quint64 m_chunkIndex = 0;
  QByteArray m_pending;
};

#endif // MM_BACKUPFILEWRITER_H
