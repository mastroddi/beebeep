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
#ifndef MM_PASSWORDFILE_H
#define MM_PASSWORDFILE_H

#include <QString>

class QFile;

/**
 * @namespace PasswordFile
 * @brief The one way a password given in a file is read: --network-password-file, --restore-backup-password-file.
 *
 * The file's content, trimmed as a password is typed (a trailing newline
 * from `echo "secret" > file` is no part of it); the file is left where it
 * is, the person's. **Deliberately unbuffered**: a buffered QFile copies a
 * small file through its own buffer, freed unwiped, so the password's bytes
 * would stay in this process; read unbuffered they go straight into the one
 * array, which is wiped with every text made from it but the result.
 */
namespace PasswordFile
{

/** @brief The most a password file holds: a password, with room; a bigger file is refused. */
inline constexpr qint64 c_maxBytes = 64 * 1024;

/**
 * @brief Reads the password file at path into *password.
 * @return False when it cannot be opened, or holds more than c_maxBytes; an empty password is the caller's to refuse.
 */
[[nodiscard]] bool read( const QString& path, QString* password );

/** @brief read() on a file not yet open -- the test seam, for a QFile that watches how it is read. */
[[nodiscard]] bool read( QFile& file, QString* password );

} // namespace PasswordFile

#endif // MM_PASSWORDFILE_H
