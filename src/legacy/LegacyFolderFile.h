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

#ifndef MM_LEGACYFOLDERFILE_H
#define MM_LEGACYFOLDERFILE_H

#include <QString>

/**
 * @namespace LegacyFolderFile
 * @brief Whether a file an old 5.x folder names may be read from it: a regular file that really lies inside it.
 *
 * The 5.x import also takes a folder the person chooses, which may be a
 * copy someone else handed over: a symbolic link named as the old client
 * named its own files (`cache/img-<hex>.png`, `beehosts.ini`) would
 * otherwise copy any file the person can read -- a key under `~/.ssh` --
 * into the archive or the data folder.
 */
namespace LegacyFolderFile
{

/**
 * @brief True when path is a regular file, not a symbolic link nor a Windows shortcut, whose resolved path lies under folder's resolved path.
 * @param path The file, absolute.
 * @param folder The old folder it must lie in (its subfolders included).
 */
[[nodiscard]] bool isRegularFileInside( const QString& path, const QString& folder );

} // namespace LegacyFolderFile

#endif // MM_LEGACYFOLDERFILE_H
