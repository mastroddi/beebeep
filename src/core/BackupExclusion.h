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

#ifndef MM_BACKUPEXCLUSION_H
#define MM_BACKUPEXCLUSION_H

#include <QString>

/**
 * @namespace BackupExclusion
 * @brief A file the system's backup leaves out: on iOS, the daily logs of the data folder.
 *
 * Everything else in the data folder is data a restored phone needs -- the
 * databases, the voice-message vault, the secrets file -- and goes into an
 * iCloud or Finder backup with the master secret. A log is not: it is
 * written again by every run, kept a few days, and names peers and
 * addresses. **Deliberately the attribute, not Library/Caches**: iOS may
 * empty Caches when the storage runs low, and a problem report attaches
 * the logs the data folder holds; marked, a log stays where it is and only
 * leaves the backup. Nothing elsewhere: a desktop's backup is the person's
 * own choice of folders.
 */
namespace BackupExclusion
{

/**
 * @brief Marks path to be left out of the system's backup, where the platform has such a mark.
 * @param path An existing file.
 * @return True when the mark is set; false where there is none (every platform but iOS) or it could not be set. Says
 *         nothing in the log: the log calls it while opening its own file.
 */
bool excludeFromBackup( const QString& path );

} // namespace BackupExclusion

#endif // MM_BACKUPEXCLUSION_H
