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

#ifndef MM_FILECHUNKACKPAYLOAD_H
#define MM_FILECHUNKACKPAYLOAD_H

#include "CoreTypes.h"

#include <QByteArray>
#include <QMetaType>
#include <QUuid>

/**
 * @class FileChunkAckPayload
 * @brief Network payload carried by a Message::Type::FileChunkAck message -- drives the sender's sliding window.
 *
 * **Cumulative, not per-chunk**: ackedUpToOffset means "every byte up to
 * this offset is safely written", so one ack can cover several chunks at
 * once -- the receiving side decides its own ack cadence, this class just
 * carries whatever cumulative offset it decided to report. This is also
 * this codebase's actual fix for the legacy codebase's own complaint
 * (an ack-per-chunk stop-and-wait stall): a sliding window only works if
 * the ack that advances it can lag behind and still be correct, which a
 * cumulative offset guarantees and a per-chunk sequence number would not
 * without extra bookkeeping.
 *
 * Kept deliberately as small as FileTransferRequestPayload -- unlike
 * that class, this one *does* sit on the hot path (the header-size
 * accounting of FileChunkPayload assumes this class stays this size), so
 * no field is added here without a real need.
 */
class FileChunkAckPayload
{
public:
  /** @brief Constructs an empty (invalid) payload. */
  FileChunkAckPayload() = default;

  /**
   * @brief Constructs an acknowledgment.
   * @param message_id The announcing ChatMessage's own messageUuid().
   * @param acked_up_to_offset Every byte up to (not including) this offset is safely written.
   */
  explicit FileChunkAckPayload( const QUuid& message_id, FileSizeType acked_up_to_offset = 0 );

  /** @brief Returns the announcing ChatMessage's own messageUuid(). */
  [[nodiscard]] inline const QUuid& messageId() const noexcept;

  /** @brief Sets the announcing ChatMessage's own messageUuid(). */
  inline void setMessageId( const QUuid& message_id ) noexcept;

  /** @brief Returns the cumulative acknowledged offset. */
  [[nodiscard]] inline FileSizeType ackedUpToOffset() const noexcept;

  /** @brief Sets the cumulative acknowledged offset. */
  inline void setAckedUpToOffset( FileSizeType acked_up_to_offset ) noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is malformed, of an unsupported version, or carries a negative offset.
   * @return Reconstructed FileChunkAckPayload; default-constructed on failure.
   */
  [[nodiscard]] static FileChunkAckPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QUuid m_messageId;
  FileSizeType m_ackedUpToOffset{ 0 };
};

// Inline Functions

inline const QUuid& FileChunkAckPayload::messageId() const noexcept { return m_messageId; }
inline void FileChunkAckPayload::setMessageId( const QUuid& message_id ) noexcept { m_messageId = message_id; }

inline FileSizeType FileChunkAckPayload::ackedUpToOffset() const noexcept { return m_ackedUpToOffset; }
inline void FileChunkAckPayload::setAckedUpToOffset( FileSizeType acked_up_to_offset ) noexcept { m_ackedUpToOffset = acked_up_to_offset; }

Q_DECLARE_METATYPE( FileChunkAckPayload )

#endif // MM_FILECHUNKACKPAYLOAD_H
