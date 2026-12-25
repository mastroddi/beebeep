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

#ifndef MM_LOCALIDENTITYSTORE_H
#define MM_LOCALIDENTITYSTORE_H

#include "LocalIdentity.h"
#include "LocalIdentityResolution.h"

#include <functional>
#include <optional>

class QSettings;

/**
 * @namespace LocalIdentityStore
 * @brief The persistence half of local identity, kept separate from LocalIdentity's pure computation.
 *
 * Mirrors the ConnectionSocketConfig/ConnectionSocketConfigStore split for
 * the same reason: LocalIdentity is deliberately pure (no settings, no I/O),
 * so the one place that actually needs to read and write something durable
 * lives here instead, as its own small, focused piece.
 *
 * **Stored once, never derived again**: a uuid derived from the OS account
 * and the DNS suffix is kept in `beebeep6.ini` (`Identity/LocalUuid`, with
 * the account and domain it came from) the first time a database opens
 * under it, and every later launch takes it from there -- so a laptop
 * that moves to another network, a replaced router or a VPN does not turn
 * this installation into a new user locked out of its own database.
 * QSettings is the backing store, passed in rather than reached for, so it
 * can move later without touching this logic.
 */
namespace LocalIdentityStore
{

/**
 * @brief Whether the settings hold an `Identity/LocalUuid` that does not parse as a uuid -- hand-edited, damaged, or a later build's form.
 *
 * A value that is no text at all (a list, an `@Invalid()`, a byte array) is
 * unreadable too; only an absent key or an empty text is "nothing there".
 *
 * **The start stops on it** (CoreBootstrap), never a new identity over it:
 * the value is who this installation is to every peer. resolve() and
 * loadOrCreate() never write over it either.
 */
[[nodiscard]] bool storedUuidUnreadable( const QSettings& settings );

/**
 * @brief Chooses this installation's uuid: the stored one, else the derived one, else a fresh one.
 *
 * In order: a uuid stored by an earlier launch, returned untouched with its
 * seed; otherwise derive() over detected (today's rule, account\@DNS
 * suffix), with whether holds_database_password() finds a database
 * password under it (the data folder's owner, known before the database is
 * opened); with nothing to derive, a fresh random uuid, stored at once.
 * **Deliberately no older uuid is read**: unreleased builds have no past,
 * and a uuid one build kept for every installation of an OS account would
 * give them one identity.
 *
 * **A derived uuid is not stored here** but by confirm(), after a database has
 * opened under it: an open that succeeds cannot be wrong, while a password
 * found under a uuid can be one a failed open minted a launch ago. So a
 * launch on another network, before any uuid was stored, finds the database
 * refusing to open, stores nothing, and the first launch back on the first
 * network stores that uuid for good.
 *
 * @param settings The installation's settings (beebeep6.ini).
 * @param detected What LocalIdentity::detectOsAccount() found.
 * @param derive The derivation: LocalIdentity::deriveFromAccountAndDomain(), or the relay's own.
 * @param holds_database_password Whether the secret store holds a database password under a uuid.
 * @param derive_from_account Whether the OS account names a person here: a verified domain (it follows the person),
 * or a BeeBEEP 5 installation of this account (its peers and the bridge know it by the account). Otherwise an account
 * names nobody in particular ("user", "mastro" on every PC of one person) and the identity is never derived from it.
 * @param kept_uuid The identity the keyring kept for the platform's default data folder (MasterSecretPayload); null
 * for any other folder, or when none is kept. Taken, and stored, when the folder has none.
 * @param may_store False when this run writes nothing into the data folder: a kept or generated uuid is this run's
 * only (Source::Overridden), never stored.
 * @return A resolution whose uuid is never null.
 */
[[nodiscard]] LocalIdentityResolution resolve( QSettings& settings, const LocalIdentity::OsAccountInfo& detected,
                                               const std::function<QUuid( const QString&, const QString& )>& derive,
                                               const std::function<bool( const QUuid& )>& holds_database_password,
                                               bool derive_from_account = true, const QUuid& kept_uuid = QUuid(), bool may_store = true );

/**
 * @brief Stores a derived resolution, once a database has opened under it.
 *
 * Nothing to do for a resolution already stored, generated (stored by
 * resolve()) or overridden (`--identity-seed`, never stored), and never
 * over a uuid already stored, whatever it is.
 * @return true if this call stored it.
 */
bool confirm( QSettings& settings, const LocalIdentityResolution& resolution );

/**
 * @brief The uuid alone, with no database to ask: the stored one, else try_os_account(), else a fresh one stored at once.
 *
 * What LocalUserStore::loadOrCreate() and a bare Core in a unit test use.
 * The running application takes resolve()'s uuid instead (CoreServices) and
 * hands it to Core, so the two agree.
 *
 * The returned QUuid must never silently change afterward: every peer that
 * has ever seen this host recognizes it by this value (see LocalIdentity.h).
 *
 * @param settings Backing store; must already be open/usable.
 * @param try_os_account Overridable for tests; defaults to LocalIdentity::tryDeriveFromOsAccount().
 * @return A valid, non-null QUuid.
 */
QUuid loadOrCreate( QSettings& settings,
                     const std::function<QUuid()>& try_os_account = LocalIdentity::tryDeriveFromOsAccount );

/**
 * @brief Stores uuid as this installation's identity, over the one stored, with no seed account: a random identity.
 *
 * **The one way the stored uuid is ever overwritten**, and only for "Use a separate identity on this computer"
 * (SeparateIdentity::apply()), which carries the database password over first. Takes effect at the next start.
 */
void replace( QSettings& settings, const QUuid& uuid );

/**
 * @brief The hash of this person's own 5.x installation, as last read here: kept, since the old file can go while that 5.x still runs somewhere.
 * @return std::nullopt when no start ever looked for it: a first start, or the first after a version that did not.
 */
[[nodiscard]] std::optional<QString> legacyUserHash( const QSettings& settings );

/** @brief Keeps legacyUserHash(); empty when there is no old installation. */
void setLegacyUserHash( QSettings& settings, const QString& user_hash );

} // namespace LocalIdentityStore

#endif // MM_LOCALIDENTITYSTORE_H
