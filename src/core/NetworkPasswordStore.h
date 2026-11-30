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

#ifndef MM_NETWORKPASSWORDSTORE_H
#define MM_NETWORKPASSWORDSTORE_H

#include <QByteArray>

class QSettings;
class SecretStoreInterface;

/**
 * @namespace NetworkPasswordStore
 * @brief Persistence for this installation's own opt-in pre-shared network password (`ConnectionSocketConfig::networkPassword`).
 *
 * Split across two backing stores, mirroring the split already used by
 * every other secret this codebase persists:
 * `isEnabled()`/`setEnabled()` read/write a plain, non-secret
 * `QSettings` bool (the "Use network password" toggle a user can flip
 * without retyping the password underneath it), while `load()`/`save()`
 * read/write the actual password bytes through `SecretStoreInterface`
 * (OS keyring where available, the same `QSettingsSecretStore`
 * cleartext fallback otherwise) -- unlike DatabasePasswordStore's own
 * `loadOrCreate()`, this value is user-chosen and user-editable, not
 * auto-generated once and never touched again, so it needs a real
 * save() a settings screen can call repeatedly.
 *
 * Deliberately two independent axes: toggling the switch off never
 * discards a previously saved password, so switching it back on later
 * doesn't require retyping it. Must be the same value on every peer on
 * the network that should be able to talk to each other -- this
 * installation has no way to verify that; a mismatched password just
 * means Hello decryption fails on both sides (ConnectionSocket::sendBye()'s
 * own "check that the network password matches" message).
 */
namespace NetworkPasswordStore
{

/**
 * @brief Returns whether this installation currently applies its saved network password to new connections.
 * @param settings Backing store; must already be open/usable.
 * @return The persisted `Network/UseNetworkPassword` value, or false if never set.
 */
[[nodiscard]] bool isEnabled( QSettings& settings );

/**
 * @brief Persists whether this installation applies its saved network password to new connections.
 * @param settings Backing store; must already be open/usable.
 * @param enabled New value for `Network/UseNetworkPassword`.
 */
void setEnabled( QSettings& settings, bool enabled );

/**
 * @brief Returns the currently saved network password, independent of isEnabled().
 *
 * **"Could not read" is not "absent"**: a locked or refused keyring answers
 * neither Ok nor NotFound, and taken as no password it would open the
 * network to anyone -- out_unreadable tells the two apart, as
 * E2EIdentityStore's and DatabasePasswordStore's reads do.
 * @param secret_store Backing store, the process's one store (CoreServices::secretStore()).
 * @param out_unreadable Optional; set to true when the read failed for any reason but NotFound.
 * @return The saved password bytes, or an empty QByteArray if none was saved or it could not be read.
 */
[[nodiscard]] QByteArray load( SecretStoreInterface& secret_store, bool* out_unreadable = nullptr );

/**
 * @brief Saves (or, if password is empty, removes) the network password.
 * @param secret_store Backing store, the process's one store (CoreServices::secretStore()).
 * @param password Already-normalized (trimmed()) password bytes to save; empty removes any previously saved value instead.
 * @return False when the store refused the write or the removal: the person must be told, never left with a password they think is kept.
 */
[[nodiscard]] bool save( SecretStoreInterface& secret_store, const QByteArray& password );

/**
 * @brief The master key NetworkPasswordKeys::deriveMasterKey() made of password, when one is kept for that very password.
 *
 * Kept beside the password it is derived from, so a holder of the store
 * gains nothing it did not have, and every start skips the slow step. The
 * entry carries a check -- SHA-256 of a label and the password -- so a
 * password changed by any other way, or a label of another derivation,
 * finds no key and derives again.
 * @param secret_store Backing store, the process's one store (CoreServices::secretStore()).
 * @param password The network password the master must have been derived from: an entry whose check does not match it gives no key; empty gives none.
 * @param out_unreadable Optional; set to true when the read failed for any reason but NotFound.
 * @return The master, NetworkPasswordKeys::c_keySize bytes; empty when none is kept for password.
 */
[[nodiscard]] QByteArray loadMasterKey( SecretStoreInterface& secret_store, const QByteArray& password, bool* out_unreadable = nullptr );

/**
 * @brief Keeps master_key, derived from password, beside it -- see loadMasterKey().
 * @return False when the store refused it: every start then derives again.
 */
[[nodiscard]] bool saveMasterKey( SecretStoreInterface& secret_store, const QByteArray& password, const QByteArray& master_key );

/** @brief Forgets the kept master: the password changed. */
void removeMasterKey( SecretStoreInterface& secret_store );

/** @brief The check loadMasterKey() compares: SHA-256 of a label and password. Cheap, and no secret beside the password it is made of. */
[[nodiscard]] QByteArray masterKeyCheck( const QByteArray& password );

} // namespace NetworkPasswordStore

#endif // MM_NETWORKPASSWORDSTORE_H
