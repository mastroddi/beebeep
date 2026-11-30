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

#ifndef MM_FILETRANSFERREQUESTPAYLOAD_H
#define MM_FILETRANSFERREQUESTPAYLOAD_H

#include "CoreTypes.h"

#include <QByteArray>
#include <QMetaType>
#include <QUuid>

/**
 * @class FileTransferRequestPayload
 * @brief Network payload carried by a Message::Type::FileTransferRequest message.
 *
 * Sent by the receiving side to ask the sender to start (requestedOffset
 * == 0) or resume (requestedOffset > 0) streaming the file already
 * announced by messageId's own ChatMessage attachment --
 * Core::onFileTransferRequestMessageReceived() answers it. Correlated
 * purely by messageId (the announcing ChatMessage's own messageUuid()),
 * not a separately invented transfer/session id: see
 * ChatMessageAttachment's own doc comment for why. Low-frequency (sent
 * once per transfer start, and again only on an explicit pause/resume or
 * a reconnect), unlike FileChunk/FileChunkAck, so this class makes no
 * attempt to minimize its own wire size the way those two do.
 *
 * **retry** marks the receiver's own ask after its download failed: the
 * sender then serves the row even when it already ended it (Completed,
 * Failed), finding the bytes again if its cached copy is gone. Without
 * it, a request for an ended row is ignored -- a reconnect's re-request
 * crossing the final ack must not reopen a finished send.
 */
class FileTransferRequestPayload
{
public:
  /** @brief Constructs an empty (invalid) payload. */
  FileTransferRequestPayload() = default;

  /**
   * @brief Constructs a request to start or resume a transfer.
   * @param message_id The announcing ChatMessage's own messageUuid().
   * @param requested_offset The byte offset to start/resume from; 0 for a fresh transfer.
   */
  explicit FileTransferRequestPayload( const QUuid& message_id, FileSizeType requested_offset = 0 );

  /** @brief Returns the announcing ChatMessage's own messageUuid(). */
  [[nodiscard]] inline const QUuid& messageId() const noexcept;

  /** @brief Sets the announcing ChatMessage's own messageUuid(). */
  inline void setMessageId( const QUuid& message_id ) noexcept;

  /** @brief Returns the byte offset to start/resume streaming from. */
  [[nodiscard]] inline FileSizeType requestedOffset() const noexcept;

  /** @brief Sets the byte offset to start/resume streaming from. */
  inline void setRequestedOffset( FileSizeType requested_offset ) noexcept;

  /** @brief True for the receiver's own ask after a failed download (see the class comment). */
  [[nodiscard]] inline bool isRetry() const noexcept;

  /** @brief Marks this request as a retry after a failed download. */
  inline void setRetry( bool retry ) noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is malformed, of an unsupported version, or carries a negative offset.
   * @return Reconstructed FileTransferRequestPayload; default-constructed on failure.
   */
  [[nodiscard]] static FileTransferRequestPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QUuid m_messageId;
  FileSizeType m_requestedOffset{ 0 };
  bool m_retry{ false };
};

// Inline Functions

inline const QUuid& FileTransferRequestPayload::messageId() const noexcept { return m_messageId; }
inline void FileTransferRequestPayload::setMessageId( const QUuid& message_id ) noexcept { m_messageId = message_id; }

inline FileSizeType FileTransferRequestPayload::requestedOffset() const noexcept { return m_requestedOffset; }
inline void FileTransferRequestPayload::setRequestedOffset( FileSizeType requested_offset ) noexcept { m_requestedOffset = requested_offset; }

inline bool FileTransferRequestPayload::isRetry() const noexcept { return m_retry; }
inline void FileTransferRequestPayload::setRetry( bool retry ) noexcept { m_retry = retry; }

Q_DECLARE_METATYPE( FileTransferRequestPayload )

#endif // MM_FILETRANSFERREQUESTPAYLOAD_H
