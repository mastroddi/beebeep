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

#ifndef MM_PICKEDFILE_H
#define MM_PICKEDFILE_H

#include <QByteArray>
#include <QString>
#include <QUrl>

/**
 * @namespace PickedFile
 * @brief A file a person chose, between the URL a picker gives and the path the rest of BeeBEEP reads it by.
 *
 * **Deliberately not QUrl::toLocalFile() alone**: Android's picker gives a
 * `content://` address, for which that is empty. QFile and QFileInfo read
 * such an address by its string (its name, size and last change are asked of
 * Android), so the string is the path -- percent-encoded as Android gave it.
 * The way back is urlOf(): QUrl::fromLocalFile() would make an address the
 * name of a file.
 */
namespace PickedFile
{

/** @brief What QFile opens url by: a local path, or an Android address's string; empty for an empty url. */
[[nodiscard]] QString pathOf( const QUrl& url );

/** @brief The URL of path, as pathOf() gave it. */
[[nodiscard]] QUrl urlOf( const QString& path );

/** @brief Whether path is an Android address, which says nothing to a person and has no folder to show. */
[[nodiscard]] bool isContentAddress( const QString& path ) noexcept;

/**
 * @brief Writes bytes to the file a "Save as..." dialog gave, whole or not at all.
 *
 * A local file takes the new bytes only once all are written, what was there
 * before staying until then. **An Android address is written directly**: the
 * new file goes beside its target and is renamed onto it, which a document
 * provider does not allow, so QSaveFile refuses such an address and the
 * empty document the dialog made would stay. Every "Save as..." goes through
 * here, so that no screen meets that again.
 *
 * @param url What the dialog gave.
 * @param bytes The whole content.
 * @param error_text Why it failed, in English for the log; untouched on success.
 * @return Whether every byte is in the file.
 */
[[nodiscard]] bool write( const QUrl& url, const QByteArray& bytes, QString* error_text = nullptr );

/** @brief url as a log may name it: a local file by LogText::path(), an Android address by its scheme alone. */
[[nodiscard]] QString shownInLog( const QUrl& url );

} // namespace PickedFile

#endif // MM_PICKEDFILE_H
