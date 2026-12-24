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

#ifndef MM_PORTABLEMODE_H
#define MM_PORTABLEMODE_H

#include <QString>
#include <QStringList>

/**
 * @namespace PortableMode
 * @brief Auto-detects a "run from a USB stick" data folder when --data-folder wasn't given.
 *
 * No command-line flag gates this (deliberately): if the folder
 * BeeBEEP's own executable lives in turns out to be genuinely writable,
 * a data subfolder named after the application ("beebeep-data",
 * "beebeep-relay-data") is used automatically; otherwise this is a no-op
 * and the caller falls through to today's platform-default behavior.
 * Both --data-folder and a beebeep.rc DataFolder/Path policy (see
 * RcPolicy.h) take precedence over this -- detect() is only ever
 * consulted once neither of those produced a value.
 *
 * Deliberately excluded on macOS/Android/iOS: an app bundle/package is
 * read-only and signed, so applicationDirPath() there is never a
 * meaningful "install location" a user could carry a whole data folder
 * next to.
 */
namespace PortableMode
{

/**
 * @brief Whether a folder is one of parent_folders or below one.
 *
 * Compared by whole folder names and whatever the case, with either slash:
 * Windows' environment writes "C:\\Program Files", Qt's own paths
 * "C:/Program Files/BeeBEEP", and "C:/Program FilesX" is under neither.
 * An empty parent holds nothing.
 */
[[nodiscard]] bool isUnderAnyOf( const QString& folder, const QStringList& parent_folders );

/**
 * @brief detect()'s decision for a program in executable_folder: its data folder there, made if missing, or empty.
 *
 * Probes executable_folder itself (never the data subfolder directly --
 * only once the parent is confirmed writable is "<application name>-data"
 * created inside it).
 *
 * **Deliberately never made anew under installation_folders**, even where
 * the probe writes: whoever runs an installed BeeBEEP as administrator can
 * write there, and would have one profile started so and another one
 * started as everyone does.
 *
 * **One already there with a database in it goes on being used** while its
 * folder is writable: chats kept there must not seem lost. With no database
 * there is nothing to lose, and it is left alone.
 */
[[nodiscard]] QString dataFolderFor( const QString& executable_folder, const QString& application_name, const QStringList& installation_folders );

/**
 * @brief Returns a usable portable-mode data folder, or empty if none applies.
 *
 * dataFolderFor() on QCoreApplication::applicationDirPath(); on Windows the
 * installation folders are Program Files, Program Files (x86) and the
 * 64-bit ProgramW6432 location.
 *
 * Requires a live QCoreApplication (or subclass) instance to already
 * exist -- meant to be called from SettingsFilePath::resolve(), never
 * before the application object is constructed.
 */
[[nodiscard]] QString detect();

} // namespace PortableMode

#endif // MM_PORTABLEMODE_H
