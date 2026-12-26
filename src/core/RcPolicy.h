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

#ifndef MM_RCPOLICY_H
#define MM_RCPOLICY_H

#include "CirclesPolicy.h"
#include "DisplayNameRule.h"
#include "PublicAnnouncementsPolicy.h"
#include "HostsPolicy.h"
#include "LocalIdentity.h"
#include "PluginPolicy.h"
#include "SmartPasswordProtection.h"
#include "CataloguePolicy.h"
#include "FileTransferPolicy.h"
#include "MessageRetention.h"
#include "UpdatePolicy.h"

#include <QString>
#include <QStringList>

#include <functional>
#include <optional>

/**
 * @namespace RcPolicy
 * @brief Reads an admin-authored beebeep.rc, when one exists, for machine-wide policy that overrides every per-user/per-run choice.
 *
 * Every reader goes through RcFile, so a 5.x beebeep.rc (no `[Policy]
 * Version`) is read translated, key by key, as LegacyRcKeys decides. A
 * real admin policy file, not a convenience default -- when it sets
 * DataFolder/Path, that value
 * wins over everything else, including an explicit --data-folder on the
 * command line (CoreBootstrap::resolveDataFolder() logs, rather than
 * silently ignores, a command-line value it had to override).
 *
 * **The rc beside the executable is trusted as the executable is**
 * (ownRcFiles()): whoever can add a file to that folder can add a library
 * there or replace the program itself, so a folder an ordinary user can
 * write (a USB stick, a portable copy of his own) lets him lock only
 * himself. **Never `%ProgramData%`**: any user can create files under it,
 * and a policy there would be one user's over every other user of the
 * computer.
 */
namespace RcPolicy
{

/**
 * @brief Reads rc_file_path's "DataFolder/Path" key and resolves it exactly like DataFolderPath::resolve() would.
 *
 * Returns an empty QString, with *error left empty, when rc_file_path
 * doesn't exist or exists but sets no DataFolder/Path key at all -- both
 * are "no policy configured", not failures. A key that *is* set goes
 * through DataFolderPath::resolve() unchanged (same "{account}"
 * expansion, the same allow-list sanitization, the same path-length
 * check) -- an admin's own {account} typo or oversized path is just as
 * much a hard failure as a user's own would be, not silently ignored.
 *
 * **A path of another system is refused too**: a drive's or a server's,
 * read on Linux or macOS, would be an odd folder nobody meant. **Never a
 * relative one**: earlier versions and 5.x took it, and an office that has
 * one must still start; relativeDataFolderNotice() says what it does.
 *
 * @param rc_file_path The rc file to read; either form (RcFile), "[DataFolder]" group.
 * @param error Cleared on success (including the "no policy" case); set to a human-readable reason on failure. Must not be null.
 * @param detect_account_name Overridable for tests; defaults to LocalIdentity::detectOsAccount().accountName -- see DataFolderPath::resolve().
 */
[[nodiscard]] QString dataFolderOverride( const QString& rc_file_path, QString* error,
                                           const std::function<QString()>& detect_account_name = []() { return LocalIdentity::detectOsAccount().accountName; } );

/** @brief The words for the log when "DataFolder/Path" is relative, so that the folder hangs on where BeeBEEP is started from; empty otherwise. */
[[nodiscard]] QString relativeDataFolderNotice( const QString& rc_file_path );

/**
 * @brief The data folder versions up to 6.0.1 made of the same "DataFolder/Path", when it is another one; empty otherwise.
 *
 * They read a backslash as an ini's escape, "D:\Data\{account}" as
 * "D:ataaccount}" (RcFile::readWithEscapedPaths()), and an office may have
 * its data there. **Relative as they used it**: to the folder this program
 * was started in, so another way of starting it led elsewhere, and only this
 * start's is looked at. **Empty too for a folder named from "0"**: they read
 * "\0" as a null character, which DataFolderPath::resolve() refuses, and
 * did not start with it.
 */
[[nodiscard]] QString misreadDataFolder( const QString& rc_file_path,
                                         const std::function<QString()>& detect_account_name = []() { return LocalIdentity::detectOsAccount().accountName; } );

/**
 * @brief The words for the log when there is data in misreadDataFolder(), another folder than the one in force: both paths; empty otherwise.
 *
 * **Whatever the folder in force holds**: it has a database of its own from
 * the second start on, and an administrator reads the log days later.
 * Nothing is moved: that folder may hold the data of several accounts, and
 * which is whose only the administrator can say.
 */
[[nodiscard]] QString misreadDataFolderNotice( const QString& rc_file_path, const QString& data_folder,
                                               const std::function<QString()>& detect_account_name = []() { return LocalIdentity::detectOsAccount().accountName; } );

/**
 * @brief This version's places for beebeep.rc, highest first; none an ordinary user can write for another.
 *
 * Never configurable in a release build (`--rc-file` is a development
 * build's, CoreBootstrap::rcFilePath()) -- a policy an ordinary user could
 * redirect would not be much of a policy. Linux/Unix:
 * "/etc/beebeep/beebeep.rc", the place 5.x read first too, then the rc
 * beside the executable (the tar.gz). Windows: the rc beside the
 * executable, installed or portable. macOS: "/Library/Application
 * Support/BeeBEEP/beebeep.rc" alone -- nothing inside the signed bundle.
 * Android and iOS: nothing -- no beebeep.rc on a phone.
 */
[[nodiscard]] QStringList ownRcFiles();

/**
 * @brief Where an installed 32-bit 5.x kept its rc, read only as a 5.x file: Windows' "%ProgramFiles(x86)%/BeeBEEP/beebeep.rc"; nothing elsewhere.
 *
 * Only an administrator writes there. **Only a 5.x file counts**: a file
 * of this version found there is misplacedRcFiles()'.
 */
[[nodiscard]] QStringList legacyInstallRcFiles();

/** @brief The first of own_rc_files that is a file; else the first of legacy_install_rc_files that is a 5.x file; else the first of own_rc_files. */
[[nodiscard]] QString chooseRcFile( const QStringList& own_rc_files, const QStringList& legacy_install_rc_files );

/** @brief The beebeep.rc read: chooseRcFile( ownRcFiles(), legacyInstallRcFiles() ). */
[[nodiscard]] QString defaultRcFilePath();

/** @brief Each file of this version's form in rc_files that is not rc_file_in_force: an rc put where this version never reads one. Canonical, each once. */
[[nodiscard]] QStringList misplacedRcFiles( const QStringList& rc_files, const QString& rc_file_in_force );

/**
 * @brief The other folders a 5.x client looked in for its rc, on this platform: never read, only said.
 *
 * Linux/Unix: "/usr/local/etc/beebeep", "/usr/lib/beebeep",
 * "/usr/local/lib/beebeep". Elsewhere the folders are an old
 * installation's own (its data folder, a portable copy's folder), which
 * the 5.x import knows.
 */
[[nodiscard]] QStringList unreadLegacyRcFolders();

/**
 * @brief Each 5.x beebeep.rc in folders that is not rc_file_in_force: a policy the administrator meant, which this version does not read there.
 *
 * Only a 5.x file is named (no `[Policy] Version`): this version's own
 * file in another place is nobody's 5.x leftover. Each path once,
 * canonical.
 */
[[nodiscard]] QStringList unreadLegacyRcFiles( const QStringList& folders, const QString& rc_file_in_force );

/**
 * @brief Reads the `[Plugins]` group of rc_file_path -- `Enabled`, `DisabledCategories`, `AllowScreenCapture`, `AllowUnsigned`, `AllowExternal`, `DataFolderFirst` -- into a PluginPolicy.
 *
 * A missing file or a missing key leaves the default (plugins on, no
 * category disabled, screen capture allowed, signatures required, **no
 * external app launched**, the package's copy of a plugin first):
 * "no policy" is the normal case, not a failure. `DisabledCategories` is a comma-separated list of the
 * manifest's category words (`game`, `utility`, `communication`, case-insensitive); a word
 * that names no category is reported in *warnings and ignored, never a
 * reason to refuse the rest. `none`, or the key with nothing after it, says
 * "nothing disabled": the administrator has decided, games included. Only
 * words that name nothing decide nothing, so a slip never turns games on.
 *
 * **Deliberately the rc file only, never the user's ini**: the switch is
 * the administrator's, and a user who could flip it would make it no
 * switch at all.
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line per unknown category word; may be null.
 */
[[nodiscard]] PluginPolicy pluginPolicy( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief Reads the `[HostsFile]` group of rc_file_path -- `IgnoreUserFile`, `AcceptOnlyFromListed`, `AnnounceOnlyToListed` -- and `[Network] SearchBeyondOwnNetwork` into a HostsPolicy.
 *
 * A missing file or a missing key leaves the default (every `[HostsFile]`
 * switch off, `[Network] SearchBeyondOwnNetwork` on): the user's
 * beehosts.ini read next to the administrator's, links, Announces and
 * searches free. A value that is not a boolean is reported in *warnings
 * and leaves its switch at that default.
 *
 * **Deliberately new names, not the 5.x ones**
 * (`AllowOnlyHostAddressesFromHostsIni`, `BroadcastOnlyToHostsIni`): a
 * 5.x rc is translated by RcFile; the file an administrator writes from
 * now on says what it does.
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line per value that is not a boolean; may be null.
 */
[[nodiscard]] HostsPolicy hostsPolicy( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief Reads `[Network] MinimumPasswordProtection`: `medium` or `strong` (SmartPasswordProtection::minimumFromName()).
 * @return Empty when the rc or the key is absent -- no minimum, the default -- or names no level (a warning then).
 */
[[nodiscard]] std::optional<SmartPasswordProtection::Level> minimumPasswordProtection( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief Reads the `[Circles]` group of rc_file_path -- `Names` -- into a CirclesPolicy.
 *
 * A missing file or a missing key locks nothing: the list stays the
 * user's. `Names` is a list as QSettings reads one (`Names=Doctors,
 * Doctor A`: the names never hold a comma) and locks the list even when
 * empty -- `Names=` is "no circles", the administrator's. A name longer
 * than the rules allow is shortened by CircleName::fitted(), the same way
 * on every machine, and reported in *warnings; a name the rules refuse
 * otherwise, or one that no longer fits, is reported and left out, never
 * a reason to refuse the rest or the start.
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line per name shortened or left out; may be null.
 */
[[nodiscard]] CirclesPolicy circlesPolicy( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief Reads the `[PublicAnnouncements]` group of rc_file_path into a PublicAnnouncementsPolicy.
 *
 * `HearPeopleNearby` and `ShowBusinesses` are each locked by a boolean word, on
 * its own; empty or absent leaves it to the person; another word is a
 * warning and locks it off. `HearSos` is true unless the rc says false; a
 * word that is no boolean is a warning and keeps help heard.
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line per word that is no boolean; may be null.
 */
[[nodiscard]] PublicAnnouncementsPolicy publicAnnouncementsPolicy( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief Reads `[Bluetooth] Enabled` of rc_file_path: true when the administrator keeps Bluetooth off on this computer.
 *
 * Only false turns it off. Empty, absent or true says nothing: true does
 * not turn Bluetooth on where the system itself is left alone
 * (BluetoothTurnedOff). Another word is a warning and off, the safe side,
 * as `[PublicAnnouncements]`' switches do.
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for a word that is no boolean; may be null.
 */
[[nodiscard]] bool turnsBluetoothOff( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief Reads `[Security] AlwaysDeleteSecurely` of rc_file_path: the administrator's "Always delete data securely", locked by a boolean word.
 *
 * Empty or absent leaves it to the person (nullopt); another word is a
 * warning and locks it off, as `[PublicAnnouncements]`' switches do.
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for a word that is no boolean; may be null.
 */
[[nodiscard]] std::optional<bool> alwaysDeleteSecurely( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief Reads `[Chat] VoiceMessages` of rc_file_path: whether voice notes are recorded and accepted, locked by a boolean word.
 *
 * Empty or absent leaves it to the person (nullopt); another word is a
 * warning and turns them off, as `[Security] AlwaysDeleteSecurely` does.
 * A 5.x `[BeeBEEP] DisableVoiceMessages` comes here inverted (RcFile).
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for a word that is no boolean; may be null.
 */
[[nodiscard]] std::optional<bool> voiceMessages( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief Reads `[Chat] KeepMessages` of rc_file_path: how long every chat's messages are kept, locked by a word (MessageRetention::ruleFromWord()).
 *
 * Empty or absent leaves it to the person (nullopt). **Another word is a
 * warning and locks it on Forever**, never left to the person: an office
 * that must keep its messages and wrote the word wrong would have them
 * deleted by somebody's own shorter rule. An error never deletes.
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for a word it does not know, the ones it knows in it; may be null.
 */
[[nodiscard]] std::optional<MessageRetention::Rule> keepMessages( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief `[BEEP] Send` of rc_file_path: false lets this installation only receive in BEEP; true or no key, it sends.
 *
 * Another word is a warning and sends. A 5.x `[BeeBEEP]
 * EnableChatWithAllUsers` comes here (RcFile).
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for a word it does not know; may be null.
 */
[[nodiscard]] bool beepSend( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief `[Identity] DisplayNameSource`, `FullNameOrder` and `AllowDisplayNameChange` of rc_file_path: where the local user's name comes from, and whether the person may change it.
 *
 * The source is `smart` (default), `account`, `fullname` or `directory`;
 * another word is a warning and `smart`. The order, `firstLast` (default) or `lastFirst`,
 * counts with `fullname` only; another word is a warning and `firstLast`.
 * The change is allowed unless the rc says false. The names the system
 * and the domain give are the caller's to fill. A 5.x rc's
 * `UseUserFullName=true` comes here as `fullname`, its `AllowEditNickname`
 * as the change, the same value (RcFile).
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for a word it does not know; may be null.
 */
[[nodiscard]] DisplayNameRule displayNameRule( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief Reads `[Security] AutoAcceptKeyChanges` of rc_file_path: true when the administrator makes every changed key wait for the person.
 *
 * `false` (or no, off, 0) locks the automatic acceptance off. Empty or
 * absent leaves it to the person. **Deliberately only false locks**: an
 * administrator can add a protection, never take one away -- `true` would
 * accept every changed key for someone who chose to confirm each, so it is
 * a warning and leaves the choice to the person. A word that is no boolean
 * is a warning and locks it off: an unreadable rule errs on the side of
 * the protection.
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for `true` or a word that is no boolean; may be null.
 */
[[nodiscard]] bool keyChangesWaitForThePerson( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief True when the administrator's `[Network] PasswordHoldersAreContacts` counts every peer linked under the network password as a contact.
 *
 * An office's standing rule, never a person's setting: off when the key is
 * missing, and **a word that is no boolean is a warning and leaves it off**
 * -- an unreadable rule grants nobody anything (Core::isContactByPolicy()).
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for a word that is no boolean; may be null.
 */
[[nodiscard]] bool passwordHoldersAreContacts( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief True when the administrator's `[Office] Locked` holds Settings > Office on: the network password in use, the circles not paused, no switch of them changeable.
 * @param rc_file_path The administrator's `beebeep.rc`.
 * @param warnings Receives one line for a value that is not a boolean word.
 */
[[nodiscard]] bool officeLocked( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief Reads the `[Updates]` group of rc_file_path -- `Check` (`notify` or `off`) and `Source` (an https URL) -- into an UpdatePolicy.
 *
 * A missing file or key leaves the default: checking, at the site's file.
 * A value that is neither word, or a Source that is not https, is reported
 * in *warnings and leaves the default.
 * **Deliberately the rc file only**, as pluginPolicy(): the switch is the
 * administrator's.
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line per value refused; may be null.
 */
[[nodiscard]] UpdatePolicy updatePolicy( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief Reads the `[Catalogue]` group of rc_file_path -- `Fetch` (`on` or `off`) and `Source` (an https folder) -- the defaults without a file or a key.
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Filled with one line for another word or a Source that is not https: the default is kept, and the line names the Source's host, never its path. May be null.
 */
[[nodiscard]] CataloguePolicy cataloguePolicy( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief Reads `[CrashReport] Notice` of rc_file_path (`on` or `off`): whether the start after an unexpected end may say so.
 *
 * Only the notice: the report is still made and listed.
 * @param rc_file_path The rc file; a missing file allows it.
 * @param warnings Receives a line for a value it does not know, when given.
 * @return False only for `off`.
 */
[[nodiscard]] bool crashNoticeAllowed( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief Reads `[Screenshot] Enabled` of rc_file_path: whether the composer offers BeeBEEP's own Screenshot.
 *
 * **Only that entry**: a picture pasted from the clipboard can come from
 * any program, so it stays the file types' (`[FileTransfer]
 * AllowedExtensions`) alone, as every other file sent.
 * @param rc_file_path The rc file; a missing file allows it.
 * @param warnings Receives a line for a value that is no bool, when given.
 * @return False only for a false value.
 */
[[nodiscard]] bool screenshotsAllowed( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief Reads `[FileTransfer] AllowedExtensions` of rc_file_path into a FileTransferPolicy.
 *
 * A comma list as an administrator writes it -- "*.jpg, *.pdf" or "jpg,
 * pdf" -- each item trimmed, a leading `*` and `.` dropped, lower case,
 * each once; `*.` alone is "files without an extension"; `*` or `*.*`
 * allows every file. A missing file, a missing key or an empty list
 * allows every file. **Deliberately the rc file only**: the list is the
 * administrator's.
 * @param rc_file_path The rc file, either form (RcFile).
 */
[[nodiscard]] FileTransferPolicy fileTransferPolicy( const QString& rc_file_path );

/**
 * @brief The named parameters rc_file_path sets, each in its own section (RcKeys::parameterSections()): (name, value) in the sections' order.
 *
 * A name in another store's section is not taken (the log calls it an
 * unknown key). The values are as written: Core::setNamedParameter()
 * judges them, as it does --param's.
 * @param rc_file_path The rc file, either form (RcFile).
 */
[[nodiscard]] QList<QPair<QString, QString>> namedParameters( const QString& rc_file_path );

/**
 * @brief `[Window] StartAtLogin` of rc_file_path: the administrator's default for the first-run switch, nothing when the rc does not say.
 *
 * @param rc_file_path The rc file, either form (RcFile).
 */
[[nodiscard]] std::optional<bool> startAtLoginDefault( const QString& rc_file_path );

/**
 * @brief `[Presence] AwayAfterMinutes` of rc_file_path: the administrator's default minutes before Away, 0 never, nothing when the rc does not say.
 *
 * A default, never a lock: the person may change it. Not a whole number is
 * a warning and says nothing; past 0..30 it is clamped, with a warning.
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for a value it cannot take as it is; may be null.
 */
[[nodiscard]] std::optional<int> awayAfterMinutesDefault( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief `[Notifications] BeepSound` of rc_file_path: the administrator's default sound of a new message, nothing when the rc does not say.
 *
 * A default, never a lock: the person may change it. "beebeep", "beebeep5"
 * or "system"; **"own" is refused** with a warning, as is an unknown word:
 * a file named in an rc is a file nobody at this computer chose.
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for a value it refuses; may be null.
 */
[[nodiscard]] std::optional<QString> beepSoundDefault( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief `[Notifications] FlashWindow` of rc_file_path: whether a notification flashes the window for who has not chosen, nothing when the rc does not say.
 *
 * A default, never a lock: the person's own choice wins. A word that is no
 * boolean is a warning and says nothing.
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for a word that is no boolean; may be null.
 */
[[nodiscard]] std::optional<bool> flashWindowDefault( const QString& rc_file_path, QStringList* warnings = nullptr );

/** @brief `[Notifications] ShowWindow` of rc_file_path: whether a new message shows the window for who has not chosen; as flashWindowDefault(). */
[[nodiscard]] std::optional<bool> showWindowDefault( const QString& rc_file_path, QStringList* warnings = nullptr );

/** @brief `[Notifications] NewMessagesBar` of rc_file_path: whether the small bar says how many new messages wait for who has not chosen; as flashWindowDefault(). */
[[nodiscard]] std::optional<bool> newMessagesBarDefault( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief `[Users] Filter` of rc_file_path: the pill the Users list starts on -- `all`, `contacts`, `online`, `favorites` or `groups` -- nothing when the rc does not say.
 *
 * A start, never a lock: the person may change pill for the session.
 * Another word is a warning and says nothing. A 5.x `[Gui]
 * ShowOnlyOnlineUsers` comes here as `online` or `all` (RcFile).
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for a word it does not know; may be null.
 * @return The word as listed above, whatever its case in the file.
 */
[[nodiscard]] std::optional<QString> usersFilterStart( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief `[Users] Sort` of rc_file_path: the Users list's order at the start -- `byReach` or `byName` -- nothing when the rc does not say.
 *
 * A start, never a lock, as usersFilterStart(). A 5.x `[Gui]
 * UserSortingMode` comes here: 1 `byName`, any other `byReach` (RcFile).
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for a word it does not know; may be null.
 * @return The word as listed above, whatever its case in the file.
 */
[[nodiscard]] std::optional<QString> usersSortStart( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief `[Appearance] TextSize` of rc_file_path: how large BeeBEEP writes for who has not chosen, nothing when the rc does not say.
 *
 * `Small`, `Default`, `Large`, `Larger` or `Largest`, ThemeController's own
 * names. A default, never a lock: the person's own choice wins.
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for a word it does not know; may be null.
 * @return The word as listed above, whatever its case in the file.
 */
[[nodiscard]] std::optional<QString> textSizeDefault( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief `[Appearance] AlwaysShowSearch` of rc_file_path: whether the Chats and Users lists keep their search field in sight for who has not chosen, nothing when the rc does not say.
 *
 * A default, never a lock, as textSizeDefault(). A word that is no boolean
 * is a warning and says nothing.
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for a word that is no boolean; may be null.
 */
[[nodiscard]] std::optional<bool> alwaysShowSearchDefault( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief `[Appearance] ArchiveInSideBar` of rc_file_path: whether a computer's side bar starts with the Archive's icon, in place of its row in the Chats list; nothing when the rc does not say.
 *
 * A start, never a lock, as usersCompactListStart(): **not** a default for
 * who has not chosen, as the section's other keys.
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for a word that is no boolean; may be null.
 */
[[nodiscard]] std::optional<bool> archiveInSideBarStart( const QString& rc_file_path, QStringList* warnings = nullptr );

/** @brief `[Appearance] BeepInSideBar` of rc_file_path: the same for BEEP, the chat with everyone online. */
[[nodiscard]] std::optional<bool> beepInSideBarStart( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief `[Users] ShowPhotos` of rc_file_path: whether the Users and Chats lists show profile photos, locked by a boolean word.
 *
 * Empty or absent leaves it to the person (nullopt); another word is a
 * warning and leaves the photos shown. A 5.x `[Gui] ShowUserPhoto` comes
 * here as it is (RcFile).
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for a word that is no boolean; may be null.
 */
[[nodiscard]] std::optional<bool> listPhotosShown( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief `[Users] CompactList` of rc_file_path: whether the Users list starts with each person on one line, nothing when the rc does not say.
 *
 * A start, never a lock, as usersSortStart(): an office of a hundred
 * people has it on for everybody, and each may still untick it. Another
 * word is a warning and says nothing.
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for a word that is no boolean; may be null.
 */
[[nodiscard]] std::optional<bool> usersCompactListStart( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief `[Users] ShowDeviceNames` of rc_file_path: whether the Users list starts with each person's device beside their state, nothing when the rc does not say.
 *
 * A start, never a lock, as usersCompactListStart(). A 5.x
 * `[BeeBEEP] AppendHostNameToUserName=true` is read as it (RcFile).
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for a word that is no boolean; may be null.
 */
[[nodiscard]] std::optional<bool> usersShowDeviceNamesStart( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief `[Users] JustFoundMinutes` of rc_file_path: how long whom a search found is tagged "Just found", as written; nothing when the rc does not say.
 *
 * It wins over the person's own file at every start: no page of Settings
 * shows the number, so there is no choice of theirs to leave. The range
 * is SmartJustFound's to hold. What is no whole number is a warning and
 * says nothing.
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for what is no whole number; may be null.
 */
[[nodiscard]] std::optional<int> usersJustFoundMinutes( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief `[Window] ShowWelcome` of rc_file_path: false when a computer's first start asks nothing (CoreServices::setWelcomeShown()); true unless the rc says it.
 *
 * A 5.x `[BeeBEEP] UseEasyConnection=true` is read as false (RcFile).
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for a word that is no boolean; may be null.
 */
[[nodiscard]] bool showsWelcome( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief `[Window] Start` of rc_file_path: how the window comes up at every start -- `normal`, `minimized` or `tray` -- locked; nothing when the rc does not say.
 *
 * Another word is a warning and leaves the choice to the person. A 5.x
 * `[Gui] LoadOnTrayAtStartup`/`ShowMinimizedAtStartup` comes here (RcFile).
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for a word it does not know; may be null.
 */
[[nodiscard]] std::optional<QString> windowStart( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief `[ChatWindows] Enabled` of rc_file_path: whether a chat may leave the main window for one of its own, locked by a boolean word.
 *
 * Empty or absent leaves it to the person (nullopt); another word is a
 * warning and leaves it to the person too. What `[ChatWindows] EveryChat`
 * adds to it is ChatWindowsSetting's.
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for a word that is no boolean; may be null.
 */
[[nodiscard]] std::optional<bool> chatWindowsEnabled( const QString& rc_file_path, QStringList* warnings = nullptr );

/**
 * @brief `[ChatWindows] EveryChat` of rc_file_path: whether every chat opens in a window of its own, locked by a boolean word.
 *
 * Empty or absent leaves it to the person (nullopt); another word is a
 * warning and leaves it to the person too. A 5.x
 * `[Gui] AlwaysOpenNewFloatingChat=true` comes here, with `Enabled` (RcFile).
 *
 * @param rc_file_path The rc file, either form (RcFile).
 * @param warnings Appended with one line for a word that is no boolean; may be null.
 */
[[nodiscard]] std::optional<bool> chatWindowsEveryChat( const QString& rc_file_path, QStringList* warnings = nullptr );

} // namespace RcPolicy

#endif // MM_RCPOLICY_H
