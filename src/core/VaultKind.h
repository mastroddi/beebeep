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

#ifndef MM_VAULTKIND_H
#define MM_VAULTKIND_H

#include <QMetaType>

/**
 * @enum VaultKind
 * @brief What a file BeeBEEP made is: the kinds kept in beecache.db's vault, never as a plain file on disk.
 *
 * A person's own file is never copied and never has a kind: it is read
 * from where it is. Everything BeeBEEP builds to send -- a voice note, a
 * text or code sent as a file, a picture reduced for Bluetooth or
 * converted for a recipient that cannot read it, a screenshot -- is
 * built in memory, sealed into the vault under its content hash and
 * served from there.
 *
 * Stored in two places, each an INTEGER in clear: beecache.db's
 * `voice_message_vault.kind` as the value itself (0, Voice, is every row
 * from before the column), and beebeep.db's `file_transfers.vault_kind`
 * as the value plus one (0 there is a person's own file). Explicit
 * values, append-only: a stored value at or past NumVaultKinds is a
 * later build's kind and reads as unknown.
 */
enum class VaultKind : quint8 {
  Voice      = 0, /**< A recorded voice note. */
  Text       = 1, /**< A text sent as a file. */
  Code       = 2, /**< A code snippet sent as a file. */
  Reduced    = 3, /**< A picture reduced to fit Bluetooth: removed from the vault once every recipient has it, the original stays the person's. */
  Converted  = 4, /**< A picture converted for a recipient that cannot read its type: removed as Reduced is. */
  Screenshot = 5, /**< A picture of the screen, not kept in the person's Pictures folder. */
  NumVaultKinds /**< Sentinel one past the last kind, never a kind itself. */
};

/** @brief Whether kind is one this build knows: a later build's kind is kept as it is, never served. */
[[nodiscard]] constexpr bool isKnownVaultKind( VaultKind kind ) noexcept
{
  return static_cast<int>( kind ) < static_cast<int>( VaultKind::NumVaultKinds );
}

Q_DECLARE_METATYPE( VaultKind )

#endif // MM_VAULTKIND_H
