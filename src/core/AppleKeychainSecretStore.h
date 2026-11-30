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

#ifndef MM_APPLEKEYCHAINSECRETSTORE_H
#define MM_APPLEKEYCHAINSECRETSTORE_H

#include "SecretStoreInterface.h"

#include <QHash>
#include <QSet>
#include <QMutex>

/**
 * @class AppleKeychainSecretStore
 * @brief Real SecretStoreInterface backend on macOS and iOS: Keychain Services generic-password items, through Security.framework's own SecItem calls.
 *
 * **Deliberately not qtkeychain on Apple platforms**: qtkeychain's Apple
 * backend runs each query on a GCD background queue and delivers the
 * result with dispatch_async() onto the main queue, which only a
 * Cocoa/Core Foundation run loop drains. A QCoreApplication
 * (beebeep-relay, the test runners) or the "minimal" platform plugin
 * (beebeep --no-gui) never runs one, so every job waited forever and
 * those processes hung at startup.
 * SecItemCopyMatching()/SecItemAdd()/SecItemUpdate()/SecItemDelete() are
 * synchronous and thread-safe, which is exactly SecretStoreInterface's
 * own contract -- no event loop, no job object, whatever the application
 * type or calling thread.
 *
 * **Deliberately the same item shape qtkeychain wrote**: class
 * kSecClassGenericPassword, service "BeeBEEP", account = the
 * SecretStoreInterface key. A secret an earlier qtkeychain-based build
 * stored stays readable, and nothing else on the keychain collides with it.
 *
 * **On iOS, readable after the first unlock** (kSecAttrAccessibleAfterFirstUnlock,
 * never synchronizable): a start or a wake while the phone is locked still
 * reads the master secret, which the default, readable only while
 * unlocked, refused. **Deliberately not ...ThisDeviceOnly**: an encrypted
 * backup (iCloud's always, Finder's when encrypted) and a Quick Start then
 * carry the secret with the data folder, so a new or restored iPhone goes
 * on with the same identity and history; a thief still needs the passcode.
 * A new item is written with it, a write sets it, and the first read of a
 * key in a process brings an item an earlier build wrote to it. macOS
 * keeps its items in the login keychain, where the attribute does not
 * apply: nothing changes there.
 *
 * A call can still block while macOS shows its own "allow access" prompt
 * (a legacy-keychain item created by a differently signed binary) -- that
 * wait is the user's answer, not a hang.
 *
 * **Deliberately a per-process cache of every value read or written**:
 * macOS asks the user once per *access* to an item whose access list does
 * not name this binary (a differently signed build, an item an earlier
 * build wrote), so two reads of one key at startup were two prompts, and
 * rewriting an unchanged value a third. A key is fetched from the keychain
 * at most once per process; a write of the value already held is not sent.
 * The values are the ones the callers keep in memory anyway (the database
 * password, the E2E keys).
 */
class AppleKeychainSecretStore : public SecretStoreInterface
{
public:
  [[nodiscard]] Result read( const QString& key, QByteArray& out_value ) const override;
  Result write( const QString& key, const QByteArray& value ) override;
  Result remove( const QString& key ) override;

private:
  mutable QMutex m_cacheMutex;
  mutable QHash<QString, QByteArray> m_cache;
  mutable QSet<QString> m_classChecked; // iOS: the keys whose item was brought to the class this process
};

#endif // MM_APPLEKEYCHAINSECRETSTORE_H
