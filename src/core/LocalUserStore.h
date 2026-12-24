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

#ifndef MM_LOCALUSERSTORE_H
#define MM_LOCALUSERSTORE_H

#include "LocalIdentity.h"

#include <functional>

class QSettings;

/**
 * @namespace LocalUserStore
 * @brief Assembles and persists the local User's editable profile, on top of LocalIdentityStore's uuid.
 *
 * Follows the legacy codebase's own Settings::createLocalUser()/load()
 * pattern: always compute a fresh default User from whatever the OS can
 * tell us right now (LocalIdentity::suggestLocalUser()), then let any
 * previously persisted, user-editable field override that default -- one
 * field at a time, rather than branching on "is this the first run". This
 * means a brand new installation and an existing one go through the exact
 * same code path; the only difference is whether QSettings happens to
 * already have a value for a given key.
 *
 * Every UserProfile field, every UserPreferences flag, and the avatar are
 * all user-editable and persisted (see Core::updateLocalProfile()/
 * updateLocalPreferences()/updateLocalAvatar(), the only writers besides
 * this namespace's own one-time-stamp defaults below). systemInfo()
 * (account/domain/hostname) is deliberately never persisted or overridden:
 * those are live facts about the current machine, always recomputed fresh
 * every run, exactly like the legacy codebase's own createLocalUser() did for
 * the equivalent fields.
 *
 * The avatar is the one field not stored as a plain QSettings value: its
 * image bytes live in a real file, "<settings folder>/avatar.png" (the
 * same QFileInfo(settings.fileName()).absolutePath() folder
 * CoreServices::startServices()/CoreBootstrap already derive the database
 * and log paths from), with only its lastModified() timestamp kept in
 * QSettings -- base64-into-an-INI-file would repeat the exact "keep
 * binary data out of a text format" cost this codebase already avoided
 * for Message and for remote-User persistence. **The timestamp without the
 * file is a removed avatar**: the file goes, the date stays, so a peer that
 * was away still learns the picture is gone. A file that is there but
 * refused (broken, too large) is no removal: it gives neither a picture nor
 * a date, and is never deleted.
 *
 * profile().color() and profile().lastModified() are each a second,
 * differently-shaped case: generated/stamped once and saved immediately on
 * the very first run, the same idiom LocalIdentityStore already uses for a
 * freshly-minted uuid, and for the identical reason: recomputing either
 * fresh every run (like systemInfo()) would make every single restart look
 * like a real profile change to every peer -- a different avatar color
 * each launch for color(), and (for lastModified()) defeating the whole
 * point of UserProfileRequestPayload's conditional fetch (see its own
 * class comment). See ColorPalette.h for how color() is actually picked
 * and why it is never coordinated with any other peer. Both fields also
 * get a second writer now: Core::updateLocalProfile() explicitly restamps
 * lastModified() on every real edit (never trusting a caller-supplied
 * value), and color() is just another ordinary UserProfile field an edit
 * can set from here on.
 *
 * The uuid is never decided here: LocalIdentity::suggestLocalUser() derives
 * its own from whatever detect() finds, but LocalIdentityStore::loadOrCreate()
 * is the authoritative source (the stored uuid first, a persisted random one
 * when the OS offers no stable anchor), so this always overwrites the
 * suggested User's uuid with that one before returning it. The running
 * application goes one step further: Core::initializeLocalUser() gets
 * CoreServices::localPrivateUuid() as its identity, the one resolution
 * NetworkManager uses too, so the two can never disagree.
 */
namespace LocalUserStore
{

/** @return The local avatar's file, beside the settings file: what a backup carries as its Avatar entry. */
[[nodiscard]] QString avatarFilePath( const QSettings& settings );

/**
 * @brief The relay mode a local user who never picked one gets.
 *
 * **Deliberately platform-dependent**: Everyone on desktop, where relaying
 * keeps a LAN mesh connected at little cost; ContactsOnly on Android/iOS,
 * where every relayed envelope costs battery and possibly metered data.
 */
[[nodiscard]] UserPreferences::RelayMode defaultLocalRelayMode() noexcept;

/**
 * @brief Returns the local User, merging persisted overrides on top of a freshly computed default.
 * @param settings Backing store; must already be open/usable.
 * @param suggest Overridable for tests; defaults to LocalIdentity::suggestLocalUser().
 * @param now What to stamp a first-ever profile with -- ClockGuard::now(),
 * never the system clock; invalid falls back to QDateTime::currentDateTime(),
 * which is what a caller with no Core (a test) gets.
 * @param try_os_account Overridable for tests; forwarded to LocalIdentityStore::loadOrCreate() for the uuid.
 * @param may_write False on a run whose data folder holds what a later build wrote: the first colour and stamp are made for the run and never stored.
 * @return A valid User with id() == ID_LOCAL_USER.
 */
[[nodiscard]] User loadOrCreate( QSettings& settings,
                                  const QDateTime& now = QDateTime(),
                                  const std::function<User()>& suggest = []() { return LocalIdentity::suggestLocalUser(); },
                                  const std::function<QUuid()>& try_os_account = LocalIdentity::tryDeriveFromOsAccount,
                                  bool may_write = true );

/**
 * @brief Persists every editable field of the local User: the whole UserProfile, the whole UserPreferences but its circles (saveCircles()), and the avatar (see this namespace's own class comment on why the avatar is a real file, not a QSettings value).
 * @param settings Backing store; must already be open/usable.
 * @param local_user The local User whose editable fields should be saved.
 */
void save( QSettings& settings, const User& local_user );

/**
 * @brief Persists the user's own circles, `[Circles] Names` -- never written by save().
 *
 * **Deliberately apart from save()**: the administrator's rc may lock the
 * list, and the local User then holds the rc's; save() writing it would
 * put the administrator's list in place of the user's own, which must
 * come back the day the rc stops setting it. Core calls this only for a
 * list the user set.
 */
void saveCircles( QSettings& settings, const CircleList& circles );

/**
 * @brief True once the local user has gone through the UI's blocking first-run review screen at least once.
 *
 * Deliberately its own persisted flag, not derived from profile()
 * .lastModified() or from whether save() has ever been called: a user who
 * reviews the suggested defaults on that screen and accepts them
 * unchanged makes a real, final decision, but Core::updateLocalProfile()
 * correctly no-ops on a field-for-field-identical UserProfile (see its own
 * doc comment) and never calls save() -- deriving this from that path
 * would leave the review screen reappearing on every single launch for
 * anyone who never edits anything, which defeats the entire point of it
 * being a one-time screen. markConfigured() is the only writer.
 * @param settings Backing store; must already be open/usable.
 */
[[nodiscard]] bool hasBeenConfigured( const QSettings& settings );

/**
 * @brief True from a first start that asked nothing until the person answers whether BeeBEEP 5.x's contacts and groups come here.
 *
 * **Never in silence**: the welcome's import page was not shown, so a bar
 * asks, at every start while this holds (LegacyImportController).
 */
[[nodiscard]] bool isLegacyImportToOffer( const QSettings& settings );

/** @brief Records isLegacyImportToOffer(); false removes it. */
void setLegacyImportToOffer( QSettings& settings, bool to_offer );

/**
 * @brief Whether a display name was ever persisted for this installation.
 *
 * Lets a front end apply its own default name (a relay names itself after
 * the host) only on an installation where nobody has chosen one yet, instead
 * of overriding a name someone actually set.
 */
[[nodiscard]] bool hasDisplayName( const QSettings& settings );

/** @brief The last display name BeeBEEP proposed by itself: while it equals the saved one, the person chose none (LocalDisplayName). Empty when never recorded. */
[[nodiscard]] QString proposedDisplayName( const QSettings& settings );

/** @brief Records proposedDisplayName(); an empty name removes it. */
void saveProposedDisplayName( QSettings& settings, const QString& name );

/**
 * @brief The last name the Windows domain gave account_name, for a start where it does not answer; empty for another account.
 *
 * **Deliberately tied to the account's name alone**: the domain's own name
 * may read differently away from the office.
 */
[[nodiscard]] QString lastDirectoryName( const QSettings& settings, const QString& account_name );

/** @brief Keeps directory_name as account_name's lastDirectoryName(), apart from the person's own name. */
void saveDirectoryName( QSettings& settings, const QString& account_name, const QString& directory_name );

/** @brief Forgets lastDirectoryName(): the name no longer comes from the domain. */
void forgetDirectoryName( QSettings& settings );

/**
 * @brief Records that the local user has gone through the first-run review screen -- see hasBeenConfigured().
 * @param settings Backing store; must already be open/usable.
 */
void markConfigured( QSettings& settings );

} // namespace LocalUserStore

#endif // MM_LOCALUSERSTORE_H
