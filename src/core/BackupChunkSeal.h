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

#ifndef MM_BACKUPCHUNKSEAL_H
#define MM_BACKUPCHUNKSEAL_H

#include <QByteArray>

/**
 * @class BackupChunkSeal
 * @brief One chunk of a backup file's entry, sealed and opened with the file's key: AES-256-GCM, the nonce made of the entry's index and the chunk's, the entry's header and a last-chunk mark as associated data.
 *
 * **A sealed chunk is ciphertext | tag(16)**, nothing else: the nonce is
 * 4 bytes of the entry's index and the chunk's 64-bit number, both
 * big-endian, **never written** -- the reader counts them as it reads.
 * The associated data is the entry's header as the file carries it,
 * followed by one byte, 1 on the entry's last chunk and 0 on every other.
 * So a chunk moved to another place in its entry or to another entry, a
 * header altered, a chunk cut off the end (the one before it is not
 * marked last) or one added after the last fails its tag. Each chunk
 * carries at most the file's chunk size: the reader holds one chunk at a
 * time, whatever the file's size.
 *
 * **Deliberately its own class, not LinkFrameSeal**: that one is bound to
 * a link's two directional keys and to its frame compression; the nonce
 * layout is the same, so entry 0's chunk n has the nonce of a link's
 * frame n.
 */
class BackupChunkSeal
{
public:
  /** @brief The most content one chunk may carry: the bound of the chunk size a file's header names (1 MiB written today). */
  static constexpr int c_maxContentBytes = 16 * 1024 * 1024;

  /** @brief Bytes sealing adds to a chunk's content: the tag. */
  static constexpr int c_overhead = 16;

  /** @brief The nonce's size: 4 bytes of entry index, 8 of chunk number. */
  static constexpr int c_nonceSize = 12;

  /**
   * @brief A seal under file_key; the key is copied, and wiped when the seal goes.
   * @param file_key The backup file's key, 32 bytes; any other size makes a seal that refuses every call.
   */
  explicit BackupChunkSeal( const QByteArray& file_key );
  ~BackupChunkSeal();

  BackupChunkSeal( const BackupChunkSeal& ) = delete;
  BackupChunkSeal& operator=( const BackupChunkSeal& ) = delete;

  /** @brief True when the key had the right size. */
  [[nodiscard]] bool isValid() const noexcept;

  /**
   * @brief The nonce of entry_index's chunk chunk_index: the entry's index then the chunk's, big-endian.
   */
  [[nodiscard]] static QByteArray nonce( quint32 entry_index, quint64 chunk_index );

  /**
   * @brief Seals one chunk's content.
   * @param entry_index The entry's place in the file, from 0.
   * @param chunk_index The chunk's place in its entry, from 0.
   * @param entry_header The entry's header, byte for byte as the file carries it.
   * @param last_chunk True for the entry's last chunk.
   * @param content At most c_maxContentBytes; may be empty (an empty entry's one chunk).
   * @return ciphertext | tag; a null array when the seal is not valid, the content is too big or the cipher failed.
   */
  [[nodiscard]] QByteArray seal( quint32 entry_index, quint64 chunk_index, const QByteArray& entry_header, bool last_chunk, const QByteArray& content ) const;

  /**
   * @brief Opens one chunk sealed by seal() with the same indexes, header and mark.
   * @param entry_index The entry's place in the file, from 0.
   * @param chunk_index The chunk's place in its entry, from 0.
   * @param entry_header The entry's header, byte for byte as the file carries it.
   * @param last_chunk True for the entry's last chunk.
   * @param sealed ciphertext | tag, at most c_maxContentBytes + c_overhead.
   * @param content Set to the chunk's content on success; left empty otherwise. Must not be null.
   * @return False when the tag does not verify (another key, place, header or mark, or altered bytes), the sizes are wrong or the seal is not valid.
   */
  [[nodiscard]] bool open( quint32 entry_index, quint64 chunk_index, const QByteArray& entry_header, bool last_chunk, const QByteArray& sealed, QByteArray* content ) const;

private:
  QByteArray m_key;
};

#endif // MM_BACKUPCHUNKSEAL_H
