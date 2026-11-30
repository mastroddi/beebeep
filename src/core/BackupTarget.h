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

#ifndef MM_BACKUPTARGET_H
#define MM_BACKUPTARGET_H

#include <QDateTime>
#include <QString>

/**
 * @namespace BackupTarget
 * @brief Where a backup file goes: the folder offered first and the file's name. Reads only the file system: any thread.
 */
namespace BackupTarget
{

/**
 * @return The folder a backup is offered in first: the person's Documents folder, or the home folder when Documents
 * does not exist or cannot be written -- never the download folder, the one people empty, for a file that holds an
 * identity.
 */
[[nodiscard]] QString defaultFolder();

/**
 * @brief Where a backup made at moment goes in folder_path: `beebeep-<yyyy-MM-dd>-<HH-mm>.beebackup`, or the next free
 * name FileTransferDestination::uniquePath() gives (" (1)", " (2)" before the extension) when that one is taken.
 *
 * The local time, **always the 24-hour clock with two digits** whatever the
 * system's 12/24 setting: a file's name sorts by name. **Deliberately never
 * a file replaced without a word**: one function names a file that must not
 * replace another, for a received file and a backup alike.
 * @return The path; empty when folder_path does not exist.
 */
[[nodiscard]] QString newFilePath( const QString& folder_path, const QDateTime& moment );

} // namespace BackupTarget

#endif // MM_BACKUPTARGET_H
