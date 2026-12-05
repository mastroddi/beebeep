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


#ifndef MM_ANNOUNCEID_H
#define MM_ANNOUNCEID_H

#include <QByteArray>

#include <memory>

class SigningIdentity;

/**
 * @class AnnounceId
 * @brief One anonymous Announce id: a fresh Ed25519 pair made for it alone, and the sequence its datagrams carry.
 *
 * **The id is the public key**: an Announce under it is signed by its
 * private half, so it verifies against nothing but itself, and nobody can
 * speak under an id it does not hold. Linked to no identity, kept in
 * memory only and wiped with the object (SigningIdentity): a listener who
 * hears it learns that some BeeBEEP is here, never who.
 *
 * **A sequence from 1, no epoch**: a restart makes new ids, so a replay of
 * an old one is a stranger's, never a step back of a known one.
 *
 * Move-only, as the key it holds.
 */
class AnnounceId
{
public:
  /** @brief An invalid id: no key. */
  AnnounceId();
  ~AnnounceId();
  AnnounceId( AnnounceId&& ) noexcept;
  AnnounceId& operator=( AnnounceId&& ) noexcept;
  AnnounceId( const AnnounceId& ) = delete;
  AnnounceId& operator=( const AnnounceId& ) = delete;

  /** @brief A new id with a random key; invalid if the system's random source or the key derivation failed. */
  [[nodiscard]] static AnnounceId fresh();

  [[nodiscard]] bool isValid() const noexcept;

  /** @brief The 32-byte public key that is the id; empty when invalid. */
  [[nodiscard]] const QByteArray& id() const noexcept;

  /** @brief The key its datagrams are signed with; only valid when isValid(). */
  [[nodiscard]] const SigningIdentity& signingIdentity() const noexcept;

  /** @brief The next sequence to send, from 1; it stops at its largest value instead of wrapping. */
  [[nodiscard]] quint64 next() noexcept;

  /** @brief The sequence next() returned last; 0 before the first. */
  [[nodiscard]] quint64 last() const noexcept;

private:
  std::unique_ptr<SigningIdentity> mp_key;
  QByteArray m_id;
  quint64 m_sequence{ 0 };
};

#endif // MM_ANNOUNCEID_H
