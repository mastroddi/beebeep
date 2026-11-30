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

#ifndef MM_MASTERSECRETPAYLOAD_H
#define MM_MASTERSECRETPAYLOAD_H

#include <QByteArray>
#include <QUuid>

/**
 * @class MasterSecretPayload
 * @brief The value of BeeBEEP's one keyring entry (KeychainMasterSecret::c_key): the master secret, and the default
 * data folder's identity when one is kept there.
 *
 * **Deliberately inside the one entry, never an entry of its own**: macOS asks once per entry for each differently
 * signed build that reads it, and BeeBEEP keeps one entry so that one prompt is the most anyone sees. The identity --
 * the uuid and the E2E key pair (the signing key derives from it) -- rides in that same value, so a reinstall that lost
 * the data folder comes back as the same person with the same keys, and nobody sees a key change.
 * **The plain 32-byte value reads as "a master, no identity"**: the form of every entry written so far. The versioned
 * form is always longer, so the two never meet.
 */
class MasterSecretPayload
{
public:
  QByteArray master;      /**< The master secret: KeychainMasterSecret::c_size random bytes. */
  QUuid identityUuid;     /**< The default folder's identity; null when none is kept here. */
  QByteArray e2ePrivateKey; /**< Its X25519 private key; empty when no identity is kept. */
  QByteArray e2ePublicKey;  /**< Its X25519 public key; empty when no identity is kept. */
  quint8 formatVersion = 1; /**< The version read (1 for a value made here): written back, never lowered. */
  quint8 laterFlags = 0;    /**< The flag bits a later build set and this one does not know: written back as they were. */
  QByteArray trailingBytes; /**< What a later build appended after the fields this one knows: written back as it was. */

  /** @brief Whether an identity is kept beside the master: a uuid and both keys. */
  [[nodiscard]] bool hasIdentity() const noexcept;

  /**
   * @brief The versioned form, always longer than a plain master.
   *
   * **A later build's fields are written back**: its version, its flag bits
   * and its trailing bytes, so a 6.0 keeping the identity in the keyring
   * drops nothing a 6.1 put in the same entry.
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Reads either form: the plain master (exactly c_size bytes), or the versioned one.
   * @param bytes The keyring entry's value as read.
   * @param ok Set false only for a truncated or empty value; a later version's flags and trailing fields are kept, unread.
   */
  [[nodiscard]] static MasterSecretPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );
};

#endif // MM_MASTERSECRETPAYLOAD_H
