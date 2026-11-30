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


#ifndef MM_COMPACTACKPAYLOAD_H
#define MM_COMPACTACKPAYLOAD_H

#include <QByteArray>
#include <QList>

/**
 * @class CompactAckPayload
 * @brief "I have these message ids" on a narrow link: CompactContentKind::Ack.
 *
 *     version 1 | count 1 | message ids 4 x count
 *
 * The ids are the sender's CompactMessageIdCounter values the acknowledging
 * side received, big-endian; up to c_maxIds in one ack (a sealed ack of one
 * id is 41 bytes).
 */
class CompactAckPayload
{
public:
  /** @brief The most ids the count byte can say. */
  static constexpr qsizetype c_maxIds = 255;

  CompactAckPayload() = default;
  explicit CompactAckPayload( const QList<quint32>& message_ids );

  [[nodiscard]] inline const QList<quint32>& messageIds() const noexcept;

  /** @brief The content's bytes; empty when there are more than c_maxIds ids. */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Decodes a content built by toByteArray(), by this or a newer build.
   * @param bytes The content's bytes (untrusted); trailing bytes are a newer build's fields, ignored.
   * @param ok Set to false only for a truncated stream.
   * @return The content; default-constructed on failure.
   */
  [[nodiscard]] static CompactAckPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QList<quint32> m_messageIds;
};

// Inline Functions
inline const QList<quint32>& CompactAckPayload::messageIds() const noexcept { return m_messageIds; }

#endif // MM_COMPACTACKPAYLOAD_H
