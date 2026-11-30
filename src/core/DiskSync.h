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

#ifndef MM_DISKSYNC_H
#define MM_DISKSYNC_H

#include <QString>

/**
 * @namespace DiskSync
 * @brief Asks the system to put a file's bytes, or a folder's names, on the disk before it answers: what a power cut cannot undo.
 *
 * A write, a rename or a removal is first only in the system's memory; a
 * power cut may lose it, or keep a later one and lose an earlier one. A
 * step that must survive one in its order syncs what it wrote: the file
 * for its bytes, the folder for a name made, renamed or removed in it.
 *
 * **macOS**: `F_FULLFSYNC`, since a plain `fsync()` there leaves the
 * bytes in the drive's own cache; `fsync()` when the volume refuses it.
 * **Linux and the other Unix systems**: `fsync()`, a folder opened
 * read-only. **Windows**: `FlushFileBuffers()` for a file; a folder is not
 * flushed -- NTFS writes its names through its own log, in order, and a
 * folder's handle cannot be flushed by an ordinary account -- so folder()
 * answers true there.
 */
namespace DiskSync
{

/** @return True when the bytes of the file at path are on the disk; false when it cannot be opened or synced. */
[[nodiscard]] bool file( const QString& path );

/** @return True when the names in the folder at path are on the disk; false when it cannot be opened or synced. */
[[nodiscard]] bool folder( const QString& path );

} // namespace DiskSync

#endif // MM_DISKSYNC_H
