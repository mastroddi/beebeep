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

#ifndef MM_SETTINGSFILEPATH_H
#define MM_SETTINGSFILEPATH_H

#include <QString>

#include <memory>

class QSettings;

/**
 * @namespace SettingsFilePath
 * @brief Resolves where the settings file (fileName()) lives -- and with it the database and the log file, which follow its folder.
 *
 * **Deliberately a free function, not a virtual of an application class**:
 * every executable (the GUI `beebeep`, a headless node) needs the same
 * answer, and none of them derives from a `Q*Application`.
 * Precedence, first non-empty wins: the resolved data folder (a `beebeep.rc`
 * policy or `--data-folder`, both settled by the caller before this runs),
 * then PortableMode::detect(), then defaultFolder(), which depends on the
 * application name set on `QCoreApplication` -- so that must already be set.
 */
namespace SettingsFilePath
{

/**
 * @brief The settings file's name, `beebeep6.ini`: the name of its format, kept by every later version.
 *
 * **Deliberately never `beebeep.ini`**, 5.x's name: a data folder both
 * generations use -- an administrator's `[DataFolder] Path` on a share,
 * `--data-folder`, a folder moved by hand -- would have the 5.x settings
 * written over, and a 5.x still using them would lose them. **Deliberately
 * the format's name, not the version's**: the file's keys only grow, as
 * the wire's fields do, so 6.1 or 7.0 read and write the same file under
 * the same name; a new name only for a format that breaks, which those
 * rules forbid.
 */
[[nodiscard]] QString fileName();

/**
 * @brief Returns the absolute settings file path, or empty if the platform config folder could not be created.
 * @param data_folder The already-resolved data folder, or empty when none was given.
 * @param file_name The settings file name; an absolute path is returned unchanged.
 */
[[nodiscard]] QString resolve( const QString& data_folder, const QString& file_name );

/**
 * @brief The data folder when nothing chose one: the platform's place for this application's data.
 *
 * On macOS and iOS `QStandardPaths::GenericDataLocation` plus appleFolderName()
 * (`~/Library/Application Support/net.beebeep.beebeep` on a Mac, the
 * sandbox's `Library/Application Support/...` on iOS); elsewhere
 * `QStandardPaths::AppConfigLocation`.
 * **Deliberately never `AppDataLocation` on Apple**: with this
 * organisation and application name that is BeeBEEP 5's own data folder,
 * which a 6 build must never write into. **Rejected `AppConfigLocation` on
 * Apple**: it is `Library/Preferences`, which belongs to the system's
 * preferences daemon, not to a database and its files.
 */
[[nodiscard]] QString defaultFolder();

/**
 * @brief Where builds before defaultFolder() moved kept the data by default: `QStandardPaths::AppConfigLocation`.
 */
[[nodiscard]] QString previousDefaultFolder();

/**
 * @brief The folder's name on Apple: the reversed domain plus the application name, lower case ("net.beebeep.beebeep", "net.beebeep.beebeep-relay").
 */
[[nodiscard]] QString appleFolderName( const QString& application_name );

/**
 * @brief Opens the settings at a path resolve() returned: that INI file, or QSettings' native default for an empty path.
 * **Deliberately the one place that builds a settings object**: each
 * thread opens its own instance of the same file, and every instance
 * must be built alike for a change through one to be seen at once
 * through the others.
 * @param file_path The path resolve() returned, possibly empty.
 */
[[nodiscard]] std::unique_ptr<QSettings> open( const QString& file_path );

} // namespace SettingsFilePath

#endif // MM_SETTINGSFILEPATH_H
