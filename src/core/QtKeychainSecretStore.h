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

#ifndef MM_QTKEYCHAINSECRETSTORE_H
#define MM_QTKEYCHAINSECRETSTORE_H

#include "SecretStoreInterface.h"

/**
 * @class QtKeychainSecretStore
 * @brief Real SecretStoreInterface backend over qtkeychain -- Secret Service/libsecret/KWallet (Linux), Credential Manager (Windows), Keystore (Android); macOS/iOS use AppleKeychainSecretStore instead.
 *
 * Every qtkeychain job (ReadPasswordJob/WritePasswordJob/DeletePasswordJob)
 * is asynchronous by design -- it may need a D-Bus round trip or an OS
 * unlock prompt -- but SecretStoreInterface's own contract is synchronous,
 * the same style LocalIdentityStore/E2EIdentityStore already use for their
 * QSettings calls. Each call here waits for its job on a private QEventLoop
 * before returning -- or returns Result::AccessDenied if the application
 * quits during that wait, leaving the job to finish and delete itself (see
 * runJobSynchronously() in the .cpp). **Deliberately AccessDenied, never
 * Unavailable**: Unavailable means "this system has no keyring", which lets
 * a caller fall back to the settings file and keep secrets there for good;
 * a keyring that did not answer in time was not proven absent, so nothing
 * is minted or moved. **Requires a QCoreApplication
 * instance to already exist** (true of every real call site -- the
 * resolution layer is the same one that already resolves
 * LocalIdentityStore's QUuid at startup). Meant to be called a handful of
 * times at startup, never on a hot path.
 *
 * All three operations share one fixed qtkeychain "service" namespace
 * (see QtKeychainSecretStore.cpp) -- SecretStoreInterface's own key parameter is
 * qtkeychain's key within that single service, so distinct BeeBEEP secrets
 * (database password, E2E private key, ...) never collide with anything
 * else on the same OS keyring.
 */
class QtKeychainSecretStore : public SecretStoreInterface
{
public:
  [[nodiscard]] Result read( const QString& key, QByteArray& out_value ) const override;
  Result write( const QString& key, const QByteArray& value ) override;
  Result remove( const QString& key ) override;
};

#endif // MM_QTKEYCHAINSECRETSTORE_H
