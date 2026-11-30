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


#ifndef MM_COMPACTPAIRKEYSCACHE_H
#define MM_COMPACTPAIRKEYSCACHE_H

#include "CompactPairKeys.h"

#include <QByteArray>
#include <QUuid>

#include <map>

class E2EIdentityKeyExchange;

/**
 * @class CompactPairKeysCache
 * @brief The CompactPairKeys of each contact, derived once from the local identity and the contact's pinned key.
 *
 * A packet heard on a narrow link names nobody: the receiver tries the
 * tag of every contact. With a thousand contacts that is a thousand HMACs a
 * packet; this cache keeps the X25519 exchange and the HKDF out of that
 * loop. An entry is keyed by the contact's uuid and remembers the key it
 * was derived from: keysFor() with another key -- the pin changed --
 * derives again, and forget() drops it when the contact is removed.
 *
 * **Deliberately a reference to the local identity, never a copy**: the
 * private key stays where it was loaded; the identity must outlive the
 * cache.
 */
class CompactPairKeysCache
{
public:
  explicit CompactPairKeysCache( const E2EIdentityKeyExchange& local_identity );

  CompactPairKeysCache( const CompactPairKeysCache& ) = delete;
  CompactPairKeysCache& operator=( const CompactPairKeysCache& ) = delete;
  CompactPairKeysCache( CompactPairKeysCache&& ) = delete;
  CompactPairKeysCache& operator=( CompactPairKeysCache&& ) = delete;

  /**
   * @brief The pair's keys toward user, derived on first use or when pinned_key changed.
   * @param user The contact's uuid.
   * @param pinned_key The contact's pinned 32-byte X25519 identity key.
   * @return The keys, valid until the next keysFor() or forget() for user; nullptr when they cannot be derived (nothing is kept then).
   */
  [[nodiscard]] const CompactPairKeys* keysFor( const QUuid& user, const QByteArray& pinned_key );

  /** @brief Drops user's keys: the contact was removed. */
  void forget( const QUuid& user );

  /** @brief Drops every entry. */
  void clear() noexcept;

  [[nodiscard]] inline qsizetype size() const noexcept;

private:
  const E2EIdentityKeyExchange& m_localIdentity;
  std::map<QUuid, CompactPairKeys> m_keys; // CompactPairKeys is move-only and never move-assigned: a node-based map
};

// Inline Functions
inline qsizetype CompactPairKeysCache::size() const noexcept { return static_cast<qsizetype>( m_keys.size() ); }

#endif // MM_COMPACTPAIRKEYSCACHE_H
