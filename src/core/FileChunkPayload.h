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

#ifndef MM_FILECHUNKPAYLOAD_H
#define MM_FILECHUNKPAYLOAD_H

#include "CoreTypes.h"

#include <QByteArray>
#include <QMetaType>
#include <QUuid>

#include <utility>

/**
 * @class FileChunkPayload
 * @brief Network payload carried by a Message::Type::FileChunk message -- the file-transfer hot path.
 *
 * **This is the one payload class in the codebase where per-message
 * overhead actually matters**: a multi-gigabyte file means many thousands
 * of these, unlike every other Message::Type, which fires at most a few
 * times per connection lifetime or per user action. Two deliberate choices
 * follow from that, both documented here rather than left to be
 * rediscovered by profiling later:
 *
 * - **byteOffset, not a chunk index.** A single TCP stream already
 *   guarantees in-order delivery, so an index would work just as well for
 *   correctness -- but an offset makes every chunk self-describing (the
 *   receiver can seek()+write() without tracking "how many chunks have I
 *   seen so far", and a future resume/reorder-tolerant path needs no
 *   translation table).
 * - **messageId reuses the announcing ChatMessage's own QUuid, deliberately
 *   NOT a smaller invented session id**. Weighed and decided against a
 *   session id: the bandwidth cost of 16 bytes on a 64 KiB-class chunk is
 *   noise (~0.02%), and the CPU cost of a QUuid-keyed hash lookup on the
 *   receive path is negligible next to the actual chunk I/O/encryption
 *   cost at LAN cadences -- while a separate session id would need its
 *   own allocation and reconnect-renewal protocol for a gain that never
 *   materializes.
 *   Reusing messageId also means one less concept to keep consistent
 *   across FileTransferRequest/FileChunk/FileChunkAck/FileTransferControl.
 *
 * Ownership of the chunk bytes passes by move throughout this class's own
 * API (constructor takes QByteArray by value, data() returns a const
 * reference) -- callers on both ends are expected to move a buffer they
 * already own in and out, not copy it, since Qt's implicit sharing does
 * not save the physical copy this class's own toByteArray()/fromByteArray()
 * must still do to place the bytes into (or out of) the linear wire
 * buffer -- see toByteArray()'s own reserve() call.
 */
class FileChunkPayload
{
public:
  /** @brief Constructs an empty (invalid) payload. */
  FileChunkPayload() = default;

  /**
   * @brief Constructs one chunk of a file transfer.
   * @param message_id The announcing ChatMessage's own messageUuid().
   * @param byte_offset Where this chunk's data begins within the complete file.
   * @param data This chunk's raw bytes -- taken by value so an rvalue (e.g. a buffer just read from QFile) is moved in, not copied.
   * @param is_last True if this is the final chunk of the transfer.
   */
  explicit FileChunkPayload( const QUuid& message_id, FileSizeType byte_offset, QByteArray data, bool is_last = false );

  /** @brief Returns the announcing ChatMessage's own messageUuid(). */
  [[nodiscard]] inline const QUuid& messageId() const noexcept;

  /** @brief Sets the announcing ChatMessage's own messageUuid(). */
  inline void setMessageId( const QUuid& message_id ) noexcept;

  /** @brief Returns where this chunk's data begins within the complete file. */
  [[nodiscard]] inline FileSizeType byteOffset() const noexcept;

  /** @brief Sets where this chunk's data begins within the complete file. */
  inline void setByteOffset( FileSizeType byte_offset ) noexcept;

  /** @brief Returns this chunk's raw bytes. */
  [[nodiscard]] inline const QByteArray& data() const noexcept;

  /** @brief Sets this chunk's raw bytes -- takes an rvalue to avoid a copy where the caller already owns a movable buffer. */
  inline void setData( QByteArray data ) noexcept;

  /** @brief Returns whether this is the final chunk of the transfer. */
  [[nodiscard]] inline bool isLast() const noexcept;

  /** @brief Sets whether this is the final chunk of the transfer. */
  inline void setLast( bool is_last ) noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   *
   * Reserves the destination buffer's capacity up front
   * (header size + data().size()) before streaming -- without it,
   * QByteArray's default geometric growth would reallocate and re-copy
   * this chunk's own bytes (tens of KiB) potentially more than once per
   * chunk, on the single class in this codebase where that cost is paid
   * thousands of times over a large transfer.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is malformed, of an unsupported version, or carries a negative offset.
   * @return Reconstructed FileChunkPayload; default-constructed on failure.
   */
  [[nodiscard]] static FileChunkPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QUuid m_messageId;
  FileSizeType m_byteOffset{ 0 };
  QByteArray m_data;
  bool m_isLast{ false };
};

// Inline Functions

inline const QUuid& FileChunkPayload::messageId() const noexcept { return m_messageId; }
inline void FileChunkPayload::setMessageId( const QUuid& message_id ) noexcept { m_messageId = message_id; }

inline FileSizeType FileChunkPayload::byteOffset() const noexcept { return m_byteOffset; }
inline void FileChunkPayload::setByteOffset( FileSizeType byte_offset ) noexcept { m_byteOffset = byte_offset; }

inline const QByteArray& FileChunkPayload::data() const noexcept { return m_data; }
inline void FileChunkPayload::setData( QByteArray data ) noexcept { m_data = std::move( data ); }

inline bool FileChunkPayload::isLast() const noexcept { return m_isLast; }
inline void FileChunkPayload::setLast( bool is_last ) noexcept { m_isLast = is_last; }

Q_DECLARE_METATYPE( FileChunkPayload )

#endif // MM_FILECHUNKPAYLOAD_H
