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

#ifndef MM_E2EIDENTITYSTORE_H
#define MM_E2EIDENTITYSTORE_H

#include "E2EIdentityKeyExchange.h"

#include <QUuid>

class SecretStoreInterface;

/**
 * @namespace E2EIdentityStore
 * @brief The persistence half of the end-to-end identity keypair, kept separate from E2EIdentityKeyExchange's pure computation.
 *
 * Mirrors LocalIdentityStore's own idiom exactly: generate once via
 * X25519Utils::generateKeypair() if this installation has never had an
 * E2E identity before, otherwise load the previously persisted keypair
 * unchanged -- every peer that has ever pinned this installation's
 * public key (TOFU) recognizes it by that exact value, so it must
 * never silently change once it exists, exactly like LocalIdentity's
 * own QUuid.
 *
 * Backed by the process's one SecretStoreInterface -- `beebeep.secrets`
 * behind its master secret (MasterSecretStore), or the file of
 * --secret-file.
 *
 * **Namespaced per installation**, same reasoning and same mechanism as
 * DatabasePasswordStore's own class comment -- a real incident showed
 * that every installation on one machine/OS account shares one
 * `SecretStoreInterface`, so a bare, un-namespaced key let one
 * installation's keypair generation silently overwrite another's. The
 * un-namespaced keypair of earlier builds is never read: copied to every
 * uuid, it would give distinct installations one private key.
 */
namespace E2EIdentityStore
{

/**
 * @brief Returns this installation's persistent E2E identity keypair, generating and saving one on the very first call.
 * @param secret_store Backing store, the process's one store (CoreServices::secretStore()) -- this namespace has no notion of which concrete backend it is.
 * @param local_private_uuid This installation's own persistent identity, used to namespace the stored keys -- see this namespace's own class comment.
 * @param out_was_freshly_generated Optional; set to true if this call just generated a brand new keypair (vs. loading a previously persisted one). Callers that care whether every already-known peer still needs to learn this fresh key -- see Core::initializeLocalUser()'s own use of this to bump the local profile's lastModified(), the existing mechanism every peer already re-checks at every reconnect -- pass this rather than re-deriving "was this the first run" themselves.
 * @return A valid identity (its root, and the keys derived from it), or an invalid one (E2EIdentityKeyExchange::isValid() false) if generation failed on a first-ever call or if an existing keypair could not be confirmed absent (`SecretStoreInterface::Result::Unavailable`/`AccessDenied` -- deliberately never falls through to generating a replacement in that case, see the .cpp).
 */
E2EIdentityKeyExchange loadOrCreate( SecretStoreInterface& secret_store, const QUuid& local_private_uuid, bool* out_was_freshly_generated = nullptr );

/**
 * @brief Puts back a keypair the keyring kept (MasterSecretPayload) where loadOrCreate() reads it, so a lost data folder
 * comes back with the same keys; never over a keypair already there.
 * The private half is the identity's root (E2EIdentityKeyExchange::rootSecret()), the public half the X25519 key it gives.
 * @return true when the keypair is there afterwards: written now, or already the same.
 */
bool restore( SecretStoreInterface& secret_store, const QUuid& local_private_uuid, const QByteArray& private_key, const QByteArray& public_key );

} // namespace E2EIdentityStore

#endif // MM_E2EIDENTITYSTORE_H
