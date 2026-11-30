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

#ifndef MM_SIGNINFOLDERS_H
#define MM_SIGNINFOLDERS_H

#include <QString>
#include <QStringList>

/**
 * @namespace SignInFolders
 * @brief The folders the system runs at sign-in, and whether a folder is one of them or inside one.
 *
 * Received files never land there: a contact's file is downloaded with no
 * question up to a size, and a file in such a folder runs the next time
 * the person signs in (a shortcut or a script in Windows' Startup folder,
 * a `.desktop` entry in an XDG autostart folder, a launch agent's
 * property list on macOS). **Deliberately one rule for every road to the
 * download folder**: Settings, the console and the 5.x import go through
 * Core::setDownloadFolder(), and a value already saved is judged again
 * when it is read.
 */
namespace SignInFolders
{

/**
 * @brief This system's folders that run what they hold at sign-in; empty on Android and iOS.
 *
 * Windows: the user's and all users' Startup folders. Linux and the other
 * Unix desktops: `$XDG_CONFIG_HOME/autostart` (`~/.config/autostart`)
 * and `autostart` under every `$XDG_CONFIG_DIRS` entry (`/etc/xdg`).
 * macOS: `LaunchAgents` and `LaunchDaemons` in the user's and the
 * system's `Library`.
 */
[[nodiscard]] QStringList forThisSystem();

/**
 * @brief Whether folder is one of sign_in_folders or inside one, compared as resolved paths.
 *
 * **Resolved, not as written**: `..` segments are cleaned and symbolic
 * links followed (QFileInfo::canonicalFilePath()) on both sides; a folder
 * that does not exist yet is resolved through its nearest existing
 * parent, so a link to a sign-in folder with a new subfolder under it is
 * caught too. Compared without case on Windows and macOS, whose usual
 * file systems ignore it.
 * @param folder The folder to judge: absolute, as a person or a file names it.
 * @param sign_in_folders The folders to refuse, usually forThisSystem().
 * @return True when folder is, or is under, one of them.
 */
[[nodiscard]] bool contains( const QString& folder, const QStringList& sign_in_folders );

} // namespace SignInFolders

#endif // MM_SIGNINFOLDERS_H
