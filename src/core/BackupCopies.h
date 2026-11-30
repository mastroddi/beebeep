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

#ifndef MM_BACKUPCOPIES_H
#define MM_BACKUPCOPIES_H

#include <QString>

/**
 * @namespace BackupCopies
 * @brief The folder where an export's database copies wait to be streamed into the backup file, or a restore's copies wait to be put in place, and its sweep.
 *
 * `backup-copies/` in the data folder: the same volume as the live files,
 * owner-only like the data folder. Left out of the system's own backups
 * only where BackupExclusion can say so (iOS); elsewhere the copies are as
 * sealed as the live files and live only while an export runs.
 * The copies are named as their entries (BackupFileFormat::entryName()).
 * **Only an export, or a restore at a start before any service runs,
 * writes there, one at a time**, so anything there while neither runs is a
 * leftover of one that crashed or was killed.
 *
 * **Deliberately never through a link**: the copies carry the live files'
 * names, so a link at `backup-copies` (to the data folder itself, say)
 * would make a sweep remove the live databases. Our name in our folder is
 * a real folder or a leftover: a link or a file there is removed as
 * itself, and so is anything at a copy's name inside -- a link as a link,
 * a folder with what it holds -- so no export fails for ever on one.
 *
 * **Deliberately swept twice**: at every start (a crashed export's
 * gigabytes never wait for an export the person may never make again) and
 * at the start of every export (a leftover is never counted against the
 * free space, and never refuses the copy, which will not write over a
 * file). Only the copies' own names go, with their journals: a file put
 * there by hand stays, and the folder with it.
 */
namespace BackupCopies
{

/** @return The copies' folder in data_folder; nothing is created. */
[[nodiscard]] QString folderPath( const QString& data_folder );

/** @return Where the copy of the entry named entry_name goes: BackupFileFormat::entryName() of its kind. */
[[nodiscard]] QString copyPath( const QString& data_folder, const QString& entry_name );

/**
 * @brief Makes the copies' folder, a real one at its own place, owner-only and left out of the system's backups where it can be.
 * @param data_folder The data folder, which exists.
 * @return True when the folder exists and is empty of copies (swept first).
 */
[[nodiscard]] bool make( const QString& data_folder );

/**
 * @brief Removes every copy and journal by name, then the folder when nothing else is in it.
 *
 * A link or a file at the folder's own name is removed as itself, and
 * nothing is looked at through it.
 * Never called on a data folder this run does not write.
 * @param data_folder The data folder.
 * @return True when no copy is left (also when there was no folder); false when one could not be removed.
 */
[[nodiscard]] bool sweep( const QString& data_folder );

} // namespace BackupCopies

#endif // MM_BACKUPCOPIES_H
