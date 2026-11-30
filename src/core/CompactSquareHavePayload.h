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


#ifndef MM_COMPACTSQUAREHAVEPAYLOAD_H
#define MM_COMPACTSQUAREHAVEPAYLOAD_H

#include <QByteArray>
#include <QList>

/**
 * @class CompactSquareHavePayload
 * @brief What a node holds of the square: the seen keys of the public BEEPs in its store, said to a neighbour as their link comes up, so the neighbour serves only what is missing.
 *
 * Layout: `version 1 | kind 1 (CompactEnvelopeKind::LinkSquareHave) |
 * count 1 | key 8 x count`, in a link-local mesh frame only
 * (CompactMeshRouter::linkLocalFrame()): never relayed, never stored.
 * Fields are only ever appended after the keys; a reader reads a higher
 * version and ignores trailing bytes. **A count past the bytes present
 * reads the whole keys there are**: a later version may carry a filter in
 * place of the list, told by its version byte.
 *
 * **Deliberately a plain list, not a filter**: the square's store holds a
 * quarter of an hour, at most about fifty BEEPs -- c_maxKeys keys are one
 * frame, and a filter's false positives would hide a BEEP.
 */
class CompactSquareHavePayload
{
public:
  /** @brief The most keys written: what one frame carries (3 + 8 x 60 = 483 bytes, within a carried envelope). */
  static constexpr int c_maxKeys = 60;

  /** @brief The size of a key: CompactMeshRouter's seen key. */
  static constexpr qsizetype c_keySize = 8;

  CompactSquareHavePayload() = default;

  /** @brief A Have of keys; past c_maxKeys, the first c_maxKeys. A key of another size is left out. */
  explicit CompactSquareHavePayload( const QList<QByteArray>& keys );

  [[nodiscard]] inline const QList<QByteArray>& keys() const noexcept;

  /** @brief The envelope; count 0 says "I hold nothing", the newcomer asking for everything. */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Reads an envelope taken from a link-local mesh frame.
   * @param bytes The envelope (untrusted).
   * @param ok Set to false for another kind or a stream cut before its count; never for a version alone.
   */
  [[nodiscard]] static CompactSquareHavePayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QList<QByteArray> m_keys;
};

inline const QList<QByteArray>& CompactSquareHavePayload::keys() const noexcept { return m_keys; }

#endif // MM_COMPACTSQUAREHAVEPAYLOAD_H
