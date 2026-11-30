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

#ifndef MM_BACKUPFILEREADER_H
#define MM_BACKUPFILEREADER_H

#include "BackupFileFailure.h"
#include "BackupInfoPayload.h"

#include <QByteArray>
#include <QCryptographicHash>
#include <QString>

#include <memory>

class BackupChunkSeal;
class QIODevice;

/**
 * @class BackupFileReader
 * @brief Reads a `.beebackup` file from a device, entry by entry, holding at most one chunk in memory.
 *
 * readHeader(), then open() with the password (the check verified, the
 * Info entry read), then nextEntry() and readChunk() until nextEntry()
 * gives End: only then is the file whole -- its last tag or its digest
 * verified and nothing after it. **A first pass that reads every chunk
 * and keeps none is the whole check**; nothing read before End may be
 * trusted as the file's. Any failure is final.
 *
 * Header fields this build does not know (a later build's, inside the
 * header's size) are skipped; an entry of a kind it does not know is read
 * like any other, and the caller skips its content.
 */
class BackupFileReader
{
public:
  /** @param device Open for reading; not owned. */
  explicit BackupFileReader( QIODevice* device );
  ~BackupFileReader();

  BackupFileReader( const BackupFileReader& ) = delete;
  BackupFileReader& operator=( const BackupFileReader& ) = delete;

  /** @brief Reads and checks the header: NotABackup, NewerFormat or Damaged when it cannot be used. */
  [[nodiscard]] BackupFileFailure readHeader();

  /** @brief True when the header says the entries are sealed: open() needs the password. */
  [[nodiscard]] bool isSealed() const noexcept;

  /**
   * @brief Derives the key and verifies the password check (a sealed file), then reads the Info entry, which must come first.
   * @param password The person's password (BackupFileFormat::passwordBytes()); ignored for an unsealed file.
   * @return WrongPassword when the check does not verify -- not final, open() may be called again with another; Damaged when Info is not first or cannot be read.
   */
  [[nodiscard]] BackupFileFailure open( const QString& password );

  /** @brief The Info entry open() read. */
  [[nodiscard]] inline const BackupInfoPayload& info() const noexcept { return m_info; }

  /**
   * @brief Moves to the next entry, reading what is left of the current one first.
   * @param kind Set to the entry's kind (BackupEntryKind, or one this build does not know); End means the file is whole.
   * @param length Set to the entry's content length.
   */
  [[nodiscard]] BackupFileFailure nextEntry( quint8* kind, quint64* length );

  /**
   * @brief The current entry's next chunk of content.
   * @param content Set to it; empty once the entry has none left (atEntryEnd()).
   */
  [[nodiscard]] BackupFileFailure readChunk( QByteArray* content );

  /** @brief True once every chunk of the current entry was read. */
  [[nodiscard]] bool atEntryEnd() const noexcept;

private:
  BackupFileFailure fail( BackupFileFailure failure );
  bool readExact( qint64 size, QByteArray* bytes, bool to_digest = true );
  [[nodiscard]] quint64 chunkCount() const noexcept;

  QIODevice* mp_device;
  std::unique_ptr<BackupChunkSeal> mp_seal;
  QCryptographicHash m_digest{ QCryptographicHash::Sha256 };
  QByteArray m_header;
  QByteArray m_passwordCheck;
  QByteArray m_salt;
  quint32 m_timeCost = 0;
  quint32 m_memoryKib = 0;
  quint32 m_lanes = 0;
  quint32 m_chunkBytes = 0;
  bool m_sealed = false;
  bool m_headerRead = false;
  bool m_opened = false;
  bool m_failed = false;
  bool m_ended = false;
  BackupInfoPayload m_info;
  qint64 m_entryIndex = -1;
  QByteArray m_entryHeader;
  quint64 m_entryLength = 0;
  quint64 m_chunkIndex = 0;
};

#endif // MM_BACKUPFILEREADER_H
