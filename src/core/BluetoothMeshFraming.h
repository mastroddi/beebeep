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


#ifndef MM_BLUETOOTHMESHFRAMING_H
#define MM_BLUETOOTHMESHFRAMING_H

#include <QByteArray>
#include <QList>

/**
 * @class BluetoothMeshFraming
 * @brief Carries mesh frames (`hops left 1 | envelope`) over GATT writes of any size: one write each when the MTU allows, chunks otherwise.
 *
 * A frame is at most c_maxFrameSize bytes: one write, unchanged, at the
 * largest MTU (511 and up), and the 182 this build writes one write at
 * the usual one (185 and up). On a smaller link it is
 * cut into chunks, and two bits nobody else uses mark them:
 *
 *     first chunk:      hops left | 0x80 if more chunks follow, then the envelope's first bytes
 *     every other one:  0x40 | 0x80 if more follow, then the next bytes
 *
 * The hop byte never exceeds 63 (a mesh limit is at most 15), so its two
 * high bits are free; the second bit tells a first chunk from the others.
 * Writes on one characteristic of one link arrive in order, so a link's
 * framing waits for one frame at a time: a new first chunk drops a frame
 * left unfinished, a stray continuation is dropped, and so is anything
 * that would grow past c_maxFrameSize.
 *
 * **Deliberately no length field**: one would cost the byte that lets a
 * whole frame fit the usual MTU in one write.
 *
 * **Pure**: one instance per link and direction received; chunks() for
 * the sending side.
 */
class BluetoothMeshFraming
{
public:
  /** @brief The largest frame: one write at the largest MTU (BluetoothDefaults::c_maxWrittenValueLength), the hop byte and the largest envelope a relay carries. */
  static constexpr qsizetype c_maxFrameSize = 508;

  BluetoothMeshFraming() = default;

  /**
   * @brief The writes that carry frame on a link of chunk_size bytes a write.
   * @param frame A whole frame, its hop byte at most 63.
   * @param chunk_size BluetoothDefaults::chunkSizeForMtu() of the link; at least 2.
   * @return The frame itself when it fits one write; its chunks otherwise; nothing for a frame that cannot travel.
   */
  [[nodiscard]] static QList<QByteArray> chunks( const QByteArray& frame, int chunk_size );

  /**
   * @brief Takes one write received on the link.
   * @param chunk The bytes of one write (untrusted).
   * @return The whole frame, the marks cleared, when this write completes one; empty otherwise.
   */
  [[nodiscard]] QByteArray feed( const QByteArray& chunk );

  /** @brief True while a frame waits for its next chunk. */
  [[nodiscard]] inline bool isPending() const noexcept;

private:
  QByteArray m_pending;
};

// Inline Functions
inline bool BluetoothMeshFraming::isPending() const noexcept { return !m_pending.isEmpty(); }

#endif // MM_BLUETOOTHMESHFRAMING_H
