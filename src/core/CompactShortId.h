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


#ifndef MM_COMPACTSHORTID_H
#define MM_COMPACTSHORTID_H

#include <QByteArray>
#include <QHashFunctions>

/**
 * @class CompactShortId
 * @brief The 8-byte name of a signing key on a narrow link: SHA-256( "beebeep-short-id-v1" || key )[0..8].
 *
 * Only Signed compact packets carry it (from, to); a sealed link never
 * names a person. **A hint, never a proof**: it picks the candidate users
 * whose pinned signing key gives it -- the key of a lookup table, hence
 * qHash() -- and the signature decides; a collision costs one more try.
 *
 * **Deliberately from the key, not the uuid**: anyone can claim a uuid, and
 * the id must point at the key that verifies. **Deliberately 8 bytes**: 4
 * are matched by a few billion key generations, which would let a stranger's
 * own key (a public beep) look like someone else's id in an interface or a
 * log. Not the LAN's QUuid either -- but, like it, never installation-local.
 */
class CompactShortId
{
public:
  /** @brief The size of the id on the wire. */
  static constexpr qsizetype c_size = 8;

  /** @brief Constructs the null id, eight zero bytes: the "to nobody" of a beep or a presence. */
  CompactShortId();

  /** @brief The id of a signing public key; the null id for an empty key. */
  [[nodiscard]] static CompactShortId fromSigningKey( const QByteArray& signing_public_key );

  /** @brief The id as it travels; the null id unless bytes holds exactly c_size bytes. */
  [[nodiscard]] static CompactShortId fromBytes( const QByteArray& bytes );

  /** @brief The c_size bytes as they travel. */
  [[nodiscard]] inline const QByteArray& bytes() const noexcept;

  /** @brief True for eight zero bytes. */
  [[nodiscard]] bool isNull() const noexcept;

  [[nodiscard]] inline bool operator==( const CompactShortId& other ) const noexcept;

private:
  QByteArray m_bytes;
};

// Inline Functions
inline const QByteArray& CompactShortId::bytes() const noexcept { return m_bytes; }
inline bool CompactShortId::operator==( const CompactShortId& other ) const noexcept { return m_bytes == other.m_bytes; }

/** @brief Hashes the id's bytes, so a CompactShortId keys a QHash of candidates. */
[[nodiscard]] inline size_t qHash( const CompactShortId& id, size_t seed = 0 ) noexcept { return qHash( id.bytes(), seed ); }

#endif // MM_COMPACTSHORTID_H
