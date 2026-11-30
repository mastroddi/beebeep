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


#ifndef MM_COMPACTFRAGMENTPAYLOAD_H
#define MM_COMPACTFRAGMENTPAYLOAD_H

#include <QByteArray>
#include <QList>

/**
 * @class CompactFragmentPayload
 * @brief A piece of a compact envelope too long for one packet: CompactEnvelopeKind::Fragment.
 *
 *     version 1 | kind 1 | group 2 | index << 4 | (count - 1) 1 | bytes
 *
 * 5 bytes around each piece. cut() makes the pieces of one whole envelope
 * (Sealed, Signed or Tagged) after it is sealed or signed -- one seal and one
 * signature per message, not per piece -- and CompactReassembler puts them
 * back. Up to c_maxPieces in the format; a link's maximum is lower (4 on
 * LoRa, 8 on Bluetooth).
 *
 * **Deliberately no check of its own**: the group is random per message and
 * only a hint; a piece of another message under the same group makes a
 * whole that fails its GCM tag or its signature, and is dropped there.
 */
class CompactFragmentPayload
{
public:
  /** @brief The bytes a Fragment envelope adds to each piece. */
  static constexpr qsizetype c_overhead = 5;

  /** @brief The most pieces the format can say. */
  static constexpr int c_maxPieces = 16;

  CompactFragmentPayload() = default;
  CompactFragmentPayload( quint16 group, int index, int count, const QByteArray& bytes );

  [[nodiscard]] inline quint16 group() const noexcept;
  [[nodiscard]] inline int index() const noexcept;
  [[nodiscard]] inline int count() const noexcept;
  [[nodiscard]] inline const QByteArray& bytes() const noexcept;

  /** @brief True for 0 <= index < count <= c_maxPieces and some bytes. */
  [[nodiscard]] bool isWellFormed() const noexcept;

  /** @brief The packet; empty when not well formed. */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Decodes a packet built by toByteArray(), by this or a newer build.
   * @param bytes The packet (untrusted); every byte after the header is the piece.
   * @param ok Set to false for a truncated stream or a kind byte other than Fragment; isWellFormed() judges the rest.
   * @return The payload; default-constructed on failure.
   */
  [[nodiscard]] static CompactFragmentPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

  /**
   * @brief The packets that carry envelope on a link of packet_size bytes, under a random group.
   * @param envelope A whole Sealed, Signed or Tagged envelope.
   * @param packet_size The most bytes one packet of the link holds.
   * @param max_pieces The link's most pieces, at most c_maxPieces.
   * @param ok Set to true on success.
   * @return The envelope itself when it fits one packet; else its Fragment packets in order; empty when it needs more than max_pieces.
   */
  [[nodiscard]] static QList<QByteArray> cut( const QByteArray& envelope, qsizetype packet_size, int max_pieces, bool* ok = nullptr );

  /** @brief As cut(), under the given group: only for a fixed byte vector. */
  [[nodiscard]] static QList<QByteArray> cutWithGroup( const QByteArray& envelope, qsizetype packet_size, int max_pieces, quint16 group, bool* ok = nullptr );

private:
  quint16 m_group{ 0 };
  int m_index{ 0 };
  int m_count{ 0 };
  QByteArray m_bytes;
};

// Inline Functions
inline quint16 CompactFragmentPayload::group() const noexcept { return m_group; }
inline int CompactFragmentPayload::index() const noexcept { return m_index; }
inline int CompactFragmentPayload::count() const noexcept { return m_count; }
inline const QByteArray& CompactFragmentPayload::bytes() const noexcept { return m_bytes; }

#endif // MM_COMPACTFRAGMENTPAYLOAD_H
