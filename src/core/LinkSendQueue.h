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

#ifndef MM_LINKSENDQUEUE_H
#define MM_LINKSENDQUEUE_H

#include "Message.h"
#include "SmartSendClass.h"

#include <QByteArray>
#include <QList>

#include <array>
#include <optional>

/**
 * @class LinkSendQueue
 * @brief One link's frames waiting for the socket, one FIFO per SmartSendClass, handed out in priority order.
 *
 * ConnectionSocket does not write every frame into QTcpSocket's buffer
 * at once, or a chat message would wait behind a file transfer's whole
 * window: it takes from here only while its own buffer is under the cap
 * (ConnectionSocket::pumpSendQueue()), and this class answers "which
 * frame next": Control first, then Media, then Bulk.
 *
 * **A class is slowed, never starved**: while Media and Bulk both wait,
 * Bulk gets one frame each time Media has handed out
 * mediaBytesPerBulkFrame since Bulk's last one, so a live stream slows a
 * file transfer and never stops it. Control is never limited -- it is
 * small, and Core paces its own sources.
 *
 * **A fence** (SmartSendClass::Class::Fence) waits in the Bulk FIFO, so no
 * chunk queued before it is overtaken, and leaves only when Control and
 * Media are empty too: everything queued before it has gone first.
 *
 * **Pure**: no socket, no clock, no QObject -- a test drives it with a
 * fake sink.
 */
class LinkSendQueue
{
public:
  /**
   * @struct Entry
   * @brief One frame waiting, and what it is.
   */
  struct Entry
  {
    QByteArray payload;                                                 /**< The frame packed, not yet encrypted: the socket seals it at the write, where its counter is the write order. */
    qint64 wireBytes{ 0 };                                              /**< What the frame will take on the wire (encryption and length prefix included): the queue counts these. */
    Message::Type type{ Message::Type::Undefined };                     /**< What it carries, for the counters and the keepalive clock. */
    SmartSendClass::Class sendClass{ SmartSendClass::Class::Control };  /**< Which queue it waited in. */
  };

  /** @brief Media bytes after which a waiting Bulk frame gets its turn; 0 means Bulk waits for Media to empty. */
  void setMediaBytesPerBulkFrame( qint64 bytes ) noexcept;
  [[nodiscard]] inline qint64 mediaBytesPerBulkFrame() const noexcept;

  /** @brief Queues entry at the tail of its class's FIFO (a Fence at the Bulk FIFO's tail). */
  void enqueue( Entry entry );

  /**
   * @brief Puts entry in the place of a Control frame of its type already waiting, if one does; nothing otherwise.
   *
   * For a frame of which one waiting is enough -- the Pong, whose peer
   * times only its newest Ping: the newest answer takes the waiting one's
   * place, so a peer that pings and never reads holds one frame here, not
   * one per Ping.
   * @return The bytes the replaced frame took off (entry's added), or nothing when no frame of entry's type was waiting.
   */
  [[nodiscard]] std::optional<qint64> replaceWaitingControl( Entry entry );
  /** @brief The next frame to write, per the class comment's order, or nothing when every queue is empty. */
  [[nodiscard]] std::optional<Entry> takeNext();
  /** @brief The next Control or Media frame, never a Bulk one or a fence: what must still go ahead of a Bye. */
  [[nodiscard]] std::optional<Entry> takeNextAheadOfBulk();

  [[nodiscard]] bool isEmpty() const noexcept;
  /** @brief Frames of send_class waiting now. */
  [[nodiscard]] qsizetype queuedFrames( SmartSendClass::Class send_class ) const noexcept;
  /** @brief Bytes of send_class waiting now. */
  [[nodiscard]] qint64 queuedBytes( SmartSendClass::Class send_class ) const noexcept;

  /**
   * @brief Drops everything waiting: the link is gone, and so is what was queued on it.
   *
   * **The same loss as before the queues**: what sat in QTcpSocket's
   * buffer and the kernel's was lost with a dying socket too; the failover
   * pass re-sends what matters (the outbox's rows still pending, a
   * transfer resumed from the receiver's offset).
   * @return The frames dropped.
   */
  qsizetype clear() noexcept;

private:
  [[nodiscard]] static std::size_t indexOf( SmartSendClass::Class send_class ) noexcept;
  [[nodiscard]] Entry takeFrom( QList<Entry>& fifo );

  QList<Entry> m_control;
  QList<Entry> m_media;
  QList<Entry> m_bulk; /**< Bulk and Fence together: one FIFO, so a fence is never overtaken by a chunk queued before it. */
  std::array<qsizetype, static_cast<std::size_t>( SmartSendClass::Class::NumClasses )> m_frames{};
  std::array<qint64, static_cast<std::size_t>( SmartSendClass::Class::NumClasses )> m_bytes{};
  qint64 m_mediaBytesPerBulkFrame{ 262144 };
  qint64 m_mediaBytesSinceBulk{ 0 }; /**< Media handed out while Bulk waited, since Bulk's last frame. */
};

inline qint64 LinkSendQueue::mediaBytesPerBulkFrame() const noexcept { return m_mediaBytesPerBulkFrame; }

#endif // MM_LINKSENDQUEUE_H
