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

#ifndef MM_QSETTINGSSECRETSTORE_H
#define MM_QSETTINGSSECRETSTORE_H

#include "SecretStoreInterface.h"

class QSettings;

/**
 * @class QSettingsSecretStore
 * @brief Cleartext SecretStoreInterface fallback for the rare case where no OS keyring backend exists at all (see SecretStoreInterface::Result::Unavailable).
 *
 * Not a security downgrade invented for this fallback specifically --
 * QSettings cleartext is already this codebase's own deliberate,
 * already-made choice for LocalIdentityStore/E2EIdentityStore today (see
 * their own class comments). What this class adds is making that
 * fallback an explicit, permanent, *chosen* backend for the "no keyring
 * at all" case, rather than the only backend that happens to exist.
 *
 * The resolution layer (ServiceHost/CoreServices, same one that already
 * resolves LocalIdentityStore's own QUuid) decides once at startup, via a
 * real probe read against QtKeychainSecretStore -- never
 * QKeychain::isAvailable(), which does not reliably link on Linux in the
 * pinned qtkeychain release (see QtKeychainSecretStore.cpp) -- whether to
 * hand callers a QtKeychainSecretStore or this class instead, and every
 * caller (DatabaseMain, E2EIdentityStore) depends only on SecretStoreInterface&,
 * unaware of which one it got.
 *
 * On POSIX, every write() actively tightens the backing ini file to
 * owner-only (0600) and its containing directory to 0700 -- the same
 * protection `~/.ssh/id_rsa` relies on -- rather than leaving protection
 * entirely up to the user remembering to lock down their own data folder.
 * Not done on Windows: the per-user profile folder's own NTFS ACLs
 * already cover this case reasonably.
 */
class QSettingsSecretStore : public SecretStoreInterface
{
public:
  /**
   * @brief Constructs the store over an already-open settings instance.
   * @param settings Backing store; must already be open/usable, and must outlive this object.
   */
  explicit QSettingsSecretStore( QSettings& settings );

  [[nodiscard]] Result read( const QString& key, QByteArray& out_value ) const override;
  Result write( const QString& key, const QByteArray& value ) override;
  Result remove( const QString& key ) override;

private:
  QSettings& m_settings;
};

#endif // MM_QSETTINGSSECRETSTORE_H
