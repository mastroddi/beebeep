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

#ifndef MM_DISKSPACE_H
#define MM_DISKSPACE_H

#include <QtGlobal>

class QString;

/**
 * @namespace DiskSpace
 * @brief Free-space checks guarding BeeBEEP's own on-disk files (database, log) against a full or nearly-full filesystem.
 *
 * A small, stateless namespace -- same "namespace, not a class with
 * nothing to hold state for" shape as
 * Log/NetworkDefaults/CommandLineOptions -- queried by whoever is about to
 * open or grow one of those files. This namespace only ever answers "how
 * much room is there right now"; it never watches anything itself, so it
 * cannot detect a disk filling up mid-run after a successful open -- a
 * separate concern, deliberately not built yet.
 */
namespace DiskSpace
{

/**
 * A sane floor, not user-configurable today: below this, BeeBEEP's own
 * writes (a database checkpoint, a settings sync, a fresh log file) are
 * judged at real risk of failing outright rather than merely getting
 * close. Chosen generously enough to survive normal chat/database growth
 * for a good while after the warning first fires, not tuned to any exact
 * on-disk row size.
 */
constexpr qint64 c_minimumFreeBytes = 50LL * 1024 * 1024; // 50 MiB

/**
 * @brief Reports how much free space remains on the filesystem holding path.
 * @param path Any path inside the target filesystem -- typically a file about to be created or opened; only its containing directory needs to already exist.
 * @return Bytes currently available to this process, or -1 if that could not be determined (an invalid/inaccessible path, or an exotic sandbox QStorageInfo can't introspect) -- callers must treat -1 as "unknown", never as "zero".
 */
[[nodiscard]] qint64 availableBytes( const QString& path );

/**
 * @brief Checks whether path's filesystem currently has at least minimum_free_bytes available.
 *
 * **Fails open on "unknown"**: if availableBytes() cannot determine a real
 * number, this returns true rather than false. Refusing to write because
 * the check itself was inconclusive would be a worse outcome than the
 * rare, platform-specific case this guards against.
 * @param path Forwarded to availableBytes().
 * @param minimum_free_bytes Floor to compare against; defaults to c_minimumFreeBytes.
 * @return True if there is enough room, or if that couldn't be determined at all.
 */
[[nodiscard]] bool hasEnoughFreeSpace( const QString& path, qint64 minimum_free_bytes = c_minimumFreeBytes );

} // namespace DiskSpace

#endif // MM_DISKSPACE_H
