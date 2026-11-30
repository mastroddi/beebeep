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

#ifndef MM_DEFAULTFOLDERIDENTITYKEEPER_H
#define MM_DEFAULTFOLDERIDENTITYKEEPER_H

#include "MasterSecretPayload.h"
#include "SecretStoreInterface.h"

#include <QByteArray>
#include <QUuid>

/**
 * @class DefaultFolderIdentityKeeper
 * @brief The platform's default data folder's identity, kept inside BeeBEEP's one keyring entry (MasterSecretPayload).
 *
 * Made by CoreBootstrap from the one read of that entry at start, and only for the default folder with its master in
 * the OS keyring: a portable folder, `--data-folder` or an rc `DataFolder` keeps its own identity in the folder alone.
 * **No read of its own**: what the entry holds comes from the start's read. **At most one write**, and none when the
 * entry already holds the same (KeychainMasterSecret::keep()).
 */
class DefaultFolderIdentityKeeper
{
public:
  /**
   * @param keychain The OS keyring holding the entry; must outlive this object.
   * @param entry What the start read or created there.
   */
  DefaultFolderIdentityKeeper( SecretStoreInterface& keychain, const MasterSecretPayload& entry );

  DefaultFolderIdentityKeeper( const DefaultFolderIdentityKeeper& ) = delete;
  DefaultFolderIdentityKeeper& operator=( const DefaultFolderIdentityKeeper& ) = delete;

  /** @brief What the entry holds now: the master, and the identity kept beside it if any. */
  [[nodiscard]] const MasterSecretPayload& entry() const noexcept { return m_entry; }

  /**
   * @brief Keeps uuid and its E2E keypair beside the master.
   * @return true when the entry holds them afterwards (written now, or already).
   */
  bool keep( const QUuid& uuid, const QByteArray& e2e_private_key, const QByteArray& e2e_public_key );

private:
  SecretStoreInterface& m_keychain;
  MasterSecretPayload m_entry;
};

#endif // MM_DEFAULTFOLDERIDENTITYKEEPER_H
