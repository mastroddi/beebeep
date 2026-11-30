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

#ifndef MM_FOLDERACCESS_H
#define MM_FOLDERACCESS_H

#include <QString>

/**
 * @namespace FolderAccess
 * @brief A real, empirical writability probe for a directory BeeBEEP is about to depend on.
 *
 * Same "namespace, not a class with nothing to hold state for" shape as
 * DiskSpace/DataFolderPath. Its own namespace because two unrelated
 * callers need it -- PortableMode::detect() and ServiceHost's own
 * data-folder health check call it alike, rather than either duplicating
 * the probe or one borrowing the other's.
 */
namespace FolderAccess
{

/**
 * @brief Tests whether path is really writable by this process, right now.
 *
 * Deliberately a real create+write+delete probe file (QTemporaryFile,
 * auto-removed), not QDir::mkpath() or QFileInfo::isWritable() --
 * mkpath() returns true for an already-existing directory without ever
 * testing write access, and permission bits alone can lie on a
 * remounted read-only filesystem, an unusual network-share ACL, or a
 * container/sandbox mount. path itself must already exist; this never
 * creates it.
 * @param path Directory to check.
 * @return True if a temporary file was successfully created and written inside path.
 */
[[nodiscard]] bool isWritable( const QString& path );

} // namespace FolderAccess

#endif // MM_FOLDERACCESS_H
