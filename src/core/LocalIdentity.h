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

#ifndef MM_LOCALIDENTITY_H
#define MM_LOCALIDENTITY_H

#include "DirectoryNames.h"
#include "User.h"

#include <QString>
#include <QUuid>

#include <functional>

struct WindowsAccountFacts;

/**
 * @namespace LocalIdentity
 * @brief Pure, stateless helpers for deriving this host's own persistent QUuid.
 *
 * Deliberately knows nothing about settings, persistence, or UI: it only
 * answers "given what the OS tells us (or a string handed to us), what QUuid
 * would that correspond to?". Whoever assembles the app (a future
 * Settings/Core layer) decides what to do with the answer -- including
 * whether tryDeriveFromOsAccount() found anything usable, whether to persist
 * a fallback QUuid instead, and when to prompt the user for a nickname.
 *
 * Every derivation goes through QUuid::createUuidV5() against a single
 * fixed namespace UUID private to BeeBEEP (see LocalIdentity.cpp), so the
 * same input always produces the same output regardless of platform, Qt
 * version, or how many times BeeBEEP has been reinstalled -- the whole
 * point being to recognize a returning peer without any central authority
 * to ask.
 *
 * The actual OS probing is narrowed down to one function, detectOsAccount(),
 * implemented per platform (LocalIdentity_win.cpp, LocalIdentity_unix.cpp,
 * selected by CMake) -- everything else in this namespace, including
 * tryDeriveFromOsAccount() itself, is shared, platform-independent logic
 * built on top of whatever that one function reports. Windows checks a real
 * Active Directory join (accountFromWindowsFacts()); elsewhere the domain is
 * whatever DNS suffix happens to be configured, a weak heuristic.
 *
 * Whichever QUuid ends up chosen as *this host's own* identity (as opposed
 * to a one-off call recognizing someone else's nickname, say) must be
 * generated at most once and then kept forever, by whoever owns that
 * decision -- see LocalIdentityStore, which stores it once and never
 * derives it again (a derivation reads today's DNS suffix). Every peer
 * that has ever seen this host recognizes it by that QUuid regardless of
 * what its current display name says (the legacy codebase's own reason for
 * keeping a stable per-installation hash alongside the mutable nickname: a
 * peer who changes their nickname while you are offline is still found by
 * their unchanged QUuid once they reconnect, and just has their stored
 * profile updated -- see NetworkManager's identityResolutionRequested()).
 * Silently regenerating it breaks that guarantee and makes this host look
 * like a brand new peer to everyone who already knew it. The only
 * legitimate reason to generate a new one is a deliberate, explicit,
 * user-initiated reset.
 */
namespace LocalIdentity
{

/**
 * @struct OsAccountInfo
 * @brief Raw account/domain strings a platform's own detection managed to find, before any hashing.
 */
struct OsAccountInfo
{
  QString accountName; /**< OS account name, or empty if this platform/environment has nothing usable (e.g. a mobile sandbox). */
  QString domainName;  /**< Domain/realm the account belongs to, or empty if none or not applicable. */
  QString hostName;    /**< Local machine network hostname, or empty if unavailable. */
  /**
   * True only when the domain is one the account verifiably belongs to (Windows: a domain account of a joined machine,
   * accountFromWindowsFacts()). Then the account names a person and the identity follows it. **Deliberately apart
   * from domainName**: macOS and Linux keep the DNS suffix there, which BeeBEEP 5's peers know them by through the
   * bridge, but which says nothing about who this is.
   */
  bool domainVerified{ false };
};

/**
 * @brief Platform-specific: detects whatever OS account/domain information this platform's implementation can find.
 *
 * Implemented in LocalIdentity_win.cpp / LocalIdentity_unix.cpp (selected
 * by CMake); everything else in this namespace is shared and built on top
 * of this one function's result.
 *
 * @return accountName empty if nothing usable was found.
 */
[[nodiscard]] OsAccountInfo detectOsAccount();

/**
 * @brief Platform-specific: what the Windows domain calls the signed-in user (`GetUserNameExW`), empty where there is none.
 *
 * Empty off a domain, on every other system, or when the domain cannot be
 * asked. Only shown, never the identity. **May block**: Windows may look
 * for a domain controller, with no time limit it tells, so never on a
 * thread somebody waits for (DirectoryNamesAsker).
 */
[[nodiscard]] DirectoryNames directoryNames();

/**
 * @brief Tries to derive a stable QUuid from whatever detectOsAccount() finds.
 * @return A valid, non-null QUuid if a stable-enough OS anchor was found; a
 * null QUuid if this platform has nothing reliable enough to offer (e.g. a
 * mobile sandbox with no real user-account concept), in which case the
 * caller should fall back to a persisted or freshly generated QUuid instead.
 */
[[nodiscard]] QUuid tryDeriveFromOsAccount();

/**
 * @brief tryDeriveFromOsAccount() for a headless relay, so it is never mistaken for the GUI instance of the same OS account.
 *
 * **Deliberately derived, not random**: a relay started by the same user as
 * `beebeep` on the same machine -- the "turn the office PC into a relay"
 * case -- would otherwise get the *same* uuid as the GUI and the two would
 * look like one peer to everyone. Same inputs as tryDeriveFromOsAccount()
 * plus a fixed relay namespace string, so it keeps the same continuity
 * story (stable across restarts and reinstalls) while being distinct by
 * construction. `--identity-seed` still overrides it, as for `beebeep`.
 * @return A valid QUuid, or a null QUuid when this platform has no usable OS account.
 */
[[nodiscard]] QUuid tryDeriveRelayFromOsAccount();

/**
 * @brief The relay's derivation over given strings: what tryDeriveRelayFromOsAccount() applies to the detected account.
 *
 * The form LocalIdentityStore::resolve() takes, so a relay's uuid is
 * stored once like any installation's.
 * @return A valid QUuid, or a null QUuid if account_name is empty once trimmed.
 */
[[nodiscard]] QUuid deriveRelayFromAccountAndDomain( const QString& account_name, const QString& domain_name );

/**
 * @brief Derives a stable QUuid deterministically from an arbitrary string (a nickname, an email address, ...).
 * @param seed The string to derive from; leading/trailing whitespace is ignored.
 * @return A valid QUuid, or a null QUuid if seed is empty once trimmed.
 */
[[nodiscard]] QUuid deriveFromString( const QString& seed );

/**
 * @brief Who is signed in on Windows, from what the system said: a domain only when the machine is joined to one and the account is that domain's.
 *
 * A workgroup keeps no domain, whatever DNS suffix is configured, and so does
 * a local account on a joined machine (it signs in as HOST\\account). A
 * verified domain keeps its DNS name, its short name where no suffix is set.
 *
 * @param facts What detectOsAccount() read on Windows.
 * @return The account, with its domain only when verified.
 */
[[nodiscard]] OsAccountInfo accountFromWindowsFacts( const WindowsAccountFacts& facts );

/**
 * @brief Shared building block: derives a QUuid from an OS account name plus an optional domain.
 *
 * The common "how do these two strings turn into one seed" policy
 * tryDeriveFromOsAccount() and suggestLocalUser() both funnel through, so
 * that every platform's detectOsAccount() -- Windows, a future real Active
 * Directory check, or anything else -- still produces comparable output for
 * the same underlying account+domain.
 *
 * @param account_name OS account name; a null QUuid is returned if this is empty once trimmed.
 * @param domain_name Optional domain/realm; ignored if empty.
 * @return A valid QUuid, or a null QUuid if account_name is empty once trimmed.
 */
[[nodiscard]] QUuid deriveFromAccountAndDomain( const QString& account_name, const QString& domain_name );

/**
 * @brief The uuid of a person known by their BeeBEEP 5.x installation, where the account is not theirs alone.
 *
 * The seed is prefixed, so it never is an account's. **Never changed**:
 * every installation that knows the same 5.x derives the same uuid.
 * @param user_hash The hash 5.x made for the installation.
 * @return A null QUuid for an empty hash.
 */
[[nodiscard]] QUuid deriveFromLegacyHash( const QString& user_hash );

/**
 * @brief What of an OS account this installation may tell its peers: the account and domain only when they are its identity.
 *
 * The one rule both wires follow: the legacy HELLO
 * (ServiceHost's legacyConnectionConfig()) and the native
 * UserPreferences (Core::localPreferencesPayload()).
 *
 * **Only when local_uuid is derived from them, and only with the legacy
 * bridge on**: an old peer, and this user's own future migrated client,
 * recognise a user by account, so an account is announced only when it
 * is the true source of the uuid -- an identity from `--identity-seed`,
 * a stored fallback or a mobile sandbox announces none. With the bridge
 * off the installation never meets an old client, and the strings leave
 * the machine on no wire at all.
 *
 * @param os_account What detectOsAccount() found; hostName is passed through untouched.
 * @param local_uuid This installation's own identity.
 * @param legacy_bridge_enabled Whether this installation talks to BeeBEEP 5.x peers (`[Network] LegacyBridgeEnabled`).
 * @return os_account, with accountName and domainName emptied unless both conditions hold.
 */
[[nodiscard]] OsAccountInfo accountToAnnounce( const OsAccountInfo& os_account, const QUuid& local_uuid, bool legacy_bridge_enabled );

/**
 * @brief The name a first run proposes for an account: "mario.rossi" is "Mario Rossi".
 *
 * A dot and an underscore are spaces, and each word starts with a capital
 * letter; an account all in capitals is lowered first, any other keeps its
 * own. A hyphen stays. **Only a proposal**: what the person types is kept
 * exactly as typed, and an administrator's `DisplayNameSource` gives the
 * account exactly as it is.
 * @return The name, cleaned; empty when nothing of the account is left.
 */
[[nodiscard]] QString tidiedAccountName( const QString& account_name );

/** @brief Whether name is only what account_name gives, as it is or tidied, capitals aside: nobody chose it, in BeeBEEP 5.x either. */
[[nodiscard]] bool isAccountsOwnName( const QString& name, const QString& account_name );

/**
 * @brief Assembles a best-effort local User from whatever OS account detection can find.
 *
 * A pure convenience built on the rest of this namespace: the returned
 * User's privateUuid() is what tryDeriveFromOsAccount() would return for
 * the same detection (null if nothing was found), and its
 * profile().displayName() is the detected account's tidiedAccountName()
 * (empty likewise). Meant as a starting point a first-run screen can pre-fill and
 * the user is free to edit -- not a final answer. A null privateUuid()
 * means the caller still needs a fallback (LocalIdentityStore) before this
 * can actually be used as the local User.
 *
 * @param detect Overridable for tests; defaults to detectOsAccount().
 * @return A User with id() == ID_LOCAL_USER.
 */
[[nodiscard]] User suggestLocalUser( const std::function<OsAccountInfo()>& detect = detectOsAccount );

} // namespace LocalIdentity

#endif // MM_LOCALIDENTITY_H
