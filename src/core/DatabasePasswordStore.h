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

#ifndef MM_DATABASEPASSWORDSTORE_H
#define MM_DATABASEPASSWORDSTORE_H

#include <QByteArray>
#include <QUuid>

class SecretStoreInterface;

/**
 * @namespace DatabasePasswordStore
 * @brief The persistence half of DatabaseMain's own encryption password -- mirrors LocalIdentityStore/E2EIdentityStore's idiom exactly.
 *
 * Generates a random password once, on this installation's first ever
 * call, and returns the previously persisted one unchanged on every
 * call after that -- the database's own KDF salt (`db_meta`) is what
 * makes reusing the same password safe and fast across every row, so
 * this password must never silently change once real data exists
 * under it.
 *
 * **Namespaced per installation** -- a real incident showed that every
 * installation on one machine/OS account shares one
 * `SecretStoreInterface` (the OS keyring has no notion of "which
 * BeeBEEP data folder"), so a bare, un-namespaced key let one
 * installation's password generation silently overwrite another's,
 * permanently orphaning whichever database was encrypted under the
 * value that got overwritten. `local_private_uuid` is folded into the
 * stored key so two installations never collide. The un-namespaced
 * password of earlier builds is never read, nor copied.
 *
 * No first-run "let the user choose their own password instead" UI
 * exists yet -- this namespace only covers the auto-generated case. A
 * future first-run screen that offers a user-chosen password instead
 * would call `SecretStoreInterface::write()` directly with that
 * password *before* this namespace's `loadOrCreate()` ever runs, which
 * would then just find it already present and return it unchanged,
 * same as any other persisted value -- no change needed here to
 * support that later.
 */
namespace DatabasePasswordStore
{

/**
 * @brief Returns this installation's persistent database encryption password, generating and saving one on the very first call.
 * @param secret_store Backing store, the process's one store (CoreServices::secretStore()).
 * @param local_private_uuid This installation's own persistent identity (the same value passed to ServiceHost/Core), used to namespace the stored key -- see this namespace's own class comment.
 * @param p_save_failed Set to true when a first-ever password was generated but secret_store refused to keep it (a locked keyring, a full disk), false otherwise; may be null.
 * @param p_read_failed Set to true when secret_store could not read the stored password (`AccessDenied`/`Unavailable`: a locked keyring, a declined prompt), false otherwise; may be null. **Deliberately apart from a wrong password**: the data is intact, so the caller opens nothing and never offers to start fresh.
 * @return A non-empty password. Empty if the existing password could not be confirmed absent (`SecretStoreInterface::Result::Unavailable`/`AccessDenied` -- deliberately never falls through to generating a replacement in that case, since doing so would silently orphan whatever password an already-existing database was encrypted under) or if secret_store refused the write of a genuinely first-ever password: **a password nobody kept is never handed out**, or a database would be encrypted under a key lost at the next start.
 */
[[nodiscard]] QByteArray loadOrCreate( SecretStoreInterface& secret_store, const QUuid& local_private_uuid, bool* p_save_failed = nullptr, bool* p_read_failed = nullptr );

/**
 * @brief Whether a database password is stored under this uuid: a read, never a write.
 *
 * What LocalIdentityStore::resolve() asks to choose among its candidates.
 * Only a successful, non-empty read of the namespaced key counts; NotFound,
 * AccessDenied and Unavailable are all "no".
 */
[[nodiscard]] bool holdsPassword( SecretStoreInterface& secret_store, const QUuid& local_private_uuid );

/**
 * @brief Sets a database password explicitly under a uuid, ahead of any loadOrCreate() call for it -- SeparateIdentity's copy of the password under the new uuid.
 *
 * Writes directly under the same namespaced key loadOrCreate() itself
 * would use, so a subsequent loadOrCreate() call simply finds this value
 * already present and returns it unchanged, same as any other persisted
 * password. **Nobody types a database password**: the only one a person
 * types by hand is the network password.
 * @param secret_store Backing store, the process's one store (CoreServices::secretStore()).
 * @param local_private_uuid This installation's own persistent identity -- see loadOrCreate()'s own doc comment.
 * @param password Already-normalized (trimmed(), non-empty) password bytes to store.
 * @return False when secret_store refused the write: the caller must then never open a database under password.
 */
[[nodiscard]] bool setChosenPassword( SecretStoreInterface& secret_store, const QUuid& local_private_uuid, const QByteArray& password );

} // namespace DatabasePasswordStore

#endif // MM_DATABASEPASSWORDSTORE_H
