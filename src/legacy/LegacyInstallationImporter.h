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

#ifndef MM_LEGACYINSTALLATIONIMPORTER_H
#define MM_LEGACYINSTALLATIONIMPORTER_H

#include "LegacyIdentityFacts.h"
#include "LegacyImport.h"
#include "LegacyInstallation.h"
#include "LegacyInstallationLocations.h"
#include "LegacySettingsSource.h"
#include "LocalIdentity.h"

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QUuid>
#include <QVariantMap>

#include <optional>

class LegacyDirectory;

/**
 * @brief Finds and reads an old BeeBEEP 5.x installation: pure functions, reading only, nothing applied.
 *
 * **Where it looks, in this order** (candidateDataFolders()): the folder of
 * the running executable, since a user usually installs the new client over
 * the old one and an old portable installation kept its data right there; the
 * data folder named by any `beebeep.rc` found there or in the usual
 * installation folders; the old client's standard data folder;
 * `Documents/beebeep-data`. A folder the user picks by hand goes through the
 * same candidateDataFolders() with that folder as applicationDir.
 *
 * **The old `beebeep.rc` is read only to find the data**, never as policy:
 * the new client's own admin policy lives elsewhere, and a file next to a
 * user-writable executable must not lock anything. **The one exception is
 * what the old client saw**: its workgroups and their filter are read as it
 * read them, the rc's value first (findRcFile()), so that an imported
 * installation sees whom it saw -- into the user's own circles, never
 * locked.
 *
 * **Settings in the registry** (findSettings()): an old client told by its
 * `beebeep.rc` (`UseConfigurationFileIni=false`) keeps on Windows the same
 * groups and keys in the registry, and only its other files in the data
 * folder.
 *
 * **Deliberately not supported**: the system store of the other systems,
 * the profile photo kept in the registry, and the
 * `AddNicknameToDataFolder` rule beyond looking one folder deeper.
 */
namespace LegacyInstallationImporter
{

/** @return This machine's locations: the executable's folder, the standard folders, the usual installation folders per platform. */
[[nodiscard]] LegacyInstallationLocations defaultLocations();

/**
 * @brief The locations searched for a folder the person chose: that folder, and the account's name from own_locations.
 *
 * **Deliberately a folder handed over is believed about itself, not about
 * other places**: its `beebeep.rc` may name a data folder
 * (`DataFolderPath`) and a backup folder (`BackupFolderPath`) anywhere,
 * and on Windows a `//host/share` there is opened over the network, which
 * signs in to that host with the account's credentials before anything is
 * read. Those two keys are believed only from this machine's own `beebeep.rc`
 * -- one in own_locations' executable folder or installation folders,
 * written by whoever installed BeeBEEP 5.x, a share included -- so
 * rcPathsTrusted is false for any other folder. A folder copied from
 * another computer is imported by choosing the folder that holds its
 * `beebeep.ini`.
 *
 * **This user's own standard data folder stays theirs when chosen by
 * hand**: the system store is read for it as for this machine's search;
 * for any other folder only when its own `beebeep.rc` says the settings are
 * there -- a yes or no that names no other place (systemStoreNeedsRc). The
 * paths are compared as text, so no other host is asked.
 * @param folder The folder chosen: the old executable's or its data folder.
 * @param own_locations This machine's locations (defaultLocations()).
 */
[[nodiscard]] LegacyInstallationLocations locationsForFolder( const QString& folder, const LegacyInstallationLocations& own_locations );

/** @return Every folder that may hold an old `beebeep.ini`, most likely first, without duplicates. */
[[nodiscard]] QStringList candidateDataFolders( const LegacyInstallationLocations& locations );

/**
 * @brief The data folders an old `beebeep.rc` points at, by the old `Settings::searchDataFolder()` rules.
 *
 * With locations.rcPathsTrusted false, `DataFolderPath` is not followed:
 * the rc's own folder is the root, and one warning names the key, never
 * its value.
 * @return Empty when the file does not exist or sets no data folder rule.
 */
[[nodiscard]] QStringList dataFoldersFromRcFile( const QString& rc_file_path, const LegacyInstallationLocations& locations );

/** @return True if settings_file_path is a `beebeep.ini` written by an old client: a `[Version]` with a program version and a protocol below 100. */
[[nodiscard]] bool isLegacySettingsFile( const QString& settings_file_path );

/** @return The first old `beebeep.ini` found in candidateDataFolders(); empty when there is none. */
[[nodiscard]] QString findSettingsFile( const LegacyInstallationLocations& locations );

/** @return True if settings were written by an old client: the same `[Version]` test as isLegacySettingsFile(), wherever they are kept. */
[[nodiscard]] bool areLegacySettings( const QSettings& settings );

/** @return True when rc_file_path tells the old client to keep its settings in the system store (`UseConfigurationFileIni=false`). */
[[nodiscard]] bool keepsSettingsInSystemStore( const QString& rc_file_path );

/**
 * @brief Where the old settings are: the `beebeep.ini` of findSettingsFile(), or the system store.
 *
 * **As the old client chose**: it read the system store only when its
 * `beebeep.rc` said so, and never moved the settings from one to the other,
 * so a forgotten `beebeep.ini` and a live store may both exist. This
 * machine's own rc saying so puts the store first, and the ini is the
 * fallback when the store holds no old settings. **Otherwise the ini comes
 * first**, and the store is read when there is none: nothing but an old
 * client told to writes there, so its settings are proof enough when its
 * rc is not where we look (a portable copy). What was passed over is
 * logged.
 * @return Not found (LegacySettingsSource::isFound()) when there is neither.
 */
[[nodiscard]] LegacySettingsSource findSettings( const LegacyInstallationLocations& locations );

/**
 * @brief The old `beebeep.rc` whose values the old client put before the user's: the first found, as it searched.
 * @param locations The folders to search, as defaultLocations() fills them for this machine.
 * @param data_folder The old data folder (LegacyInstallation::dataFolderPath), searched after the executable's folder and before the installation folders.
 * @return Empty when there is none.
 */
[[nodiscard]] QString findRcFile( const LegacyInstallationLocations& locations, const QString& data_folder );

/**
 * @brief Reads an old installation from its `beebeep.ini`.
 * @param settings_file_path The old `beebeep.ini` (isLegacySettingsFile()).
 * @param ok Set to false when the file is not an old settings file.
 * @param rc_file_path The old `beebeep.rc` (findRcFile()), whose workgroup keys come before the user's; empty for none.
 * @param rc_paths_trusted LegacyInstallationLocations::rcPathsTrusted: false leaves the rc's `BackupFolderPath` unread (one warning names the key).
 * @return Everything read; a default LegacyInstallation on failure. A malformed contact or group is skipped, never fatal.
 */
[[nodiscard]] LegacyInstallation read( const QString& settings_file_path, bool* ok = nullptr, const QString& rc_file_path = QString(),
                                       bool rc_paths_trusted = true );

/**
 * @brief Reads an old installation from where findSettings() found its settings.
 *
 * **The photo is left out of the system store**: it is a picture as Qt 5
 * wrote it, which QSettings cannot hand back here; the log says so.
 * @param source What findSettings() returned for locations.
 * @param locations The places it was searched in: the store's opener, and whether its rc's paths are believed.
 * @param ok Set to false when there are no old settings there.
 */
[[nodiscard]] LegacyInstallation read( const LegacySettingsSource& source, const LegacyInstallationLocations& locations, bool* ok = nullptr );

/**
 * @brief Turns what read() found into what the new client stores (LegacyImport).
 *
 * Every contact and group member gets the uuid LegacyDirectory::importUsers()
 * gives, the one the bridge gives the same user when it connects, so an
 * imported contact and a later connection are one user: one per 5.x
 * installation, however many share an account name. A group gets the
 * uuid every new client derives from its old id, with the local user and
 * every member as admins. **A refused group is not created**, only
 * recorded as left, so a later old request for it is refused.
 *
 * **The workgroups become circles only where the old filter was on**: with
 * it off they were labels, and as circles they would hide people -- they
 * are named in LegacyImport::workgroupsLeftOut instead. A name too long is
 * shortened by CircleName::fitted(), as the rc and the bridge shorten it;
 * one the rules refuse otherwise is dropped; both are named.
 * **Never a 6.x identity**: a user whose 5.x hash is a uuid, or a group
 * whose 5.x id is one, is a user or group of the new client seen through a
 * 5.x -- the bridge's record only, never a contact or a group, never linked
 * to an archive. **From a folder that is not this machine's own
 * installation, the cleaned names only**: no other contact field, no
 * address, nothing of the local profile but its name, no photo.
 * @param installation What read() returned.
 * @param local_uuid This installation's uuid: never imported as a contact, always a member of the imported groups.
 * @param own_installation True when the installation was found in this machine's own usual places.
 * @param directory The bridge's directory, which **learns the users here**: what it already knows is asked, so the same file twice names the same people. **Called on the thread that owns it.**
 */
[[nodiscard]] LegacyImport toImport( const LegacyInstallation& installation, const QUuid& local_uuid, bool own_installation, LegacyDirectory& directory );

/** @brief toImport() as if nobody were known yet, and nothing learned: what a first import would bring. */
[[nodiscard]] LegacyImport toImport( const LegacyInstallation& installation, const QUuid& local_uuid, bool own_installation );

/**
 * @brief Fills what installation, this person's own, says of who they are: its hash, and whether its contacts share account names.
 * @param installation What read() gave.
 * @param facts Gets the answers; the rest of it stays as it is.
 * @param account The system account this person's identity would be derived from.
 */
void readIdentityFacts( const LegacyInstallation& installation, const LocalIdentity::OsAccountInfo& account, LegacyIdentityFacts& facts );

/**
 * @brief The old download folder worth keeping, or an empty string.
 *
 * Kept only when it was set, still exists as a folder, and is not the
 * system Downloads folder the new client uses anyway (compared after
 * QDir::cleanPath(), native separators folded). ServiceHost applies it
 * only while the user has chosen no folder of their own.
 * @param old_download_folder LegacyInstallation::downloadFolderPath.
 * @param system_downloads_folder LegacyInstallationLocations::downloadsFolder.
 */
[[nodiscard]] QString downloadFolderToImport( const QString& old_download_folder, const QString& system_downloads_folder );

// Building blocks, public for the tests

/**
 * @brief The old `[User] PresetMessages` map, name -> text, as preset messages sorted by label.
 *
 * **A key equal to its text is no name**: the old dock saved a new preset
 * under its whole text and only "Rename" gave it a short one. Otherwise
 * the key is the name, `simplified()` and cut to
 * TextRules::c_maxPresetMessageNameLength visible characters -- an
 * unnamed preset edited later kept its old text as key, and that key is
 * what the old dock showed: a label, never a reason to lose the preset. A
 * value that is not text, or is blank, is skipped. **Sorted by label,
 * A to Z** (`localeAwareCompare`, as the old dock compared): the old dock
 * listed them by name too, though Z to A, since Qt 5 sorts a header-less
 * QTreeWidget descending by default.
 * @param saved_presets The map as QSettings reads the old `@Variant(...)`.
 * @return The presets, ids left ID_INVALID.
 */
[[nodiscard]] QList<PresetMessage> presetMessagesFrom( const QVariantMap& saved_presets );

/** @brief One old `saveUserRecord()` string: host, port, info, nickname, account, favorite, color, hash, domain, last connection, birthday, first and last name, email, phone, host name. */
[[nodiscard]] std::optional<LegacyInstallationUser> parseUserRecord( const QString& saved_record );

/** @brief One old `saveGroup()` string: name, id, member count, members (2 or 5 fields each), last modified. */
[[nodiscard]] std::optional<LegacyInstallationGroup> parseGroup( const QString& saved_group );

/** @brief Undoes Qt's INI escaping of one value, as written in the file: quotes, `\\xHH`, `\\0`, `\\n`... */
[[nodiscard]] QByteArray unescapeIniValue( const QByteArray& raw_value );

/**
 * @brief The picture inside a Qt 5 `@Variant(...)` holding a QPixmap, as an old `[VCard] Photo` stores it.
 *
 * **Decoded by hand, not through QSettings**: Qt 5 numbered QPixmap 65 and
 * Qt 6 numbers it 0x1001, and a QPixmap cannot be created without a GUI
 * application anyway. The pixmap is written as a PNG, so the image starts
 * at the PNG signature and runs to its `IEND` chunk. **Never decoded**:
 * the bytes are returned as they are, checked with PngImage::isAcceptableAvatar()
 * (an old profile picture is 96x96).
 * @return The PNG bytes; empty when there is no acceptable PNG inside.
 */
[[nodiscard]] QByteArray photoFromIniVariant( const QByteArray& unescaped_value );

} // namespace LegacyInstallationImporter

#endif // MM_LEGACYINSTALLATIONIMPORTER_H
