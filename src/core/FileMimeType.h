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

#ifndef MM_FILEMIMETYPE_H
#define MM_FILEMIMETYPE_H

#include <QString>

class QFileInfo;

/**
 * @namespace FileMimeType
 * @brief What kind of file a file on this device is, by its name first and its bytes where the name does not settle it.
 */
namespace FileMimeType
{

/**
 * @brief The MIME type's name of file.
 *
 * **Deliberately not QMimeDatabase::mimeTypeForFile() for every file**: it
 * takes the ending from the path, and an Android `content://` address has
 * none -- a Word document would go as a zip, a table as plain text. There
 * the name the provider gives is asked; elsewhere nothing changes, and a
 * file whose name settles it is not even opened.
 */
[[nodiscard]] QString nameOf( const QFileInfo& file );

} // namespace FileMimeType

#endif // MM_FILEMIMETYPE_H
