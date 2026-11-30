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


#ifndef MM_SETASIDE_H
#define MM_SETASIDE_H

#include "SetAsideEntry.h"
#include "SetAsideReason.h"

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>
#include <functional>
#include <optional>

/**
 * @namespace SetAside
 * @brief The one place where BeeBEEP keeps what it would otherwise delete: `<data folder>/set-aside/<stamp>-<why>/`.
 *
 * A group of files that cannot be used any more but may still be worth
 * something (secrets that could not be read, the databases of old keys or
 * of a forgotten password, those a restore replaced) is moved into one
 * entry, never deleted. Settings lists the entries and deletes one when
 * the person asks; BeeBEEP never deletes one on its own.
 */
namespace SetAside
{

/** @brief The folder in the data folder that holds every entry. */
inline constexpr auto c_folderName = "set-aside";

/** @brief How a file is moved: QFile::rename() unless a test says otherwise. */
using RenameFunction = std::function<bool( const QString& from, const QString& to )>;

/**
 * @brief The databases' files, each with every journal: beebeep.db, beecache.db and beelegacy.db, with -wal, -shm and -journal.
 *
 * **-journal too**: on another computer's volume a database journals with
 * DELETE, and a run killed inside a write leaves a hot `-journal`. Left
 * behind, it would be played into whatever file next takes the name -- a
 * restored or a new database silently mixed with old pages -- and the file
 * set aside without it would no longer roll back.
 */
[[nodiscard]] QStringList databaseFiles();

/** @brief reason as it is written in an entry's name: "new-keys", "start-fresh", "restore", "secrets-unreadable". */
[[nodiscard]] QString reasonWord( SetAsideReason reason );

/**
 * @brief Moves the named files of data_folder into a new entry, all or none.
 *
 * Makes `set-aside/<yyyyMMdd-HHmmss>-<word>/` (a stamp already taken gets
 * "-2", "-3" before the word) and renames each file that exists into it,
 * under its own name; a name that does not exist is skipped. **All or
 * none**: when a rename fails, the files already moved are renamed back
 * and the entry is removed; a file that cannot go back stays in the entry,
 * where Settings lists it -- never neither here nor there.
 * @param data_folder The data folder the files are in; the entry is made in its set-aside folder.
 * @param reason Why the files are set aside: its reasonWord() ends the entry's name.
 * @param file_names Names relative to data_folder.
 * @param when The time the entry's name is stamped with.
 * @param rename How each file is moved, and moved back; empty: QFile::rename(), as everywhere but a test.
 * @return The entry's name; std::nullopt when nothing was moved (the folder could not be made, a rename failed, or none of the files exists).
 */
[[nodiscard]] std::optional<QString> move( const QString& data_folder, SetAsideReason reason, const QStringList& file_names, const QDateTime& when,
                                           const RenameFunction& rename = {} );

/**
 * @brief move(), and copies of other files into the same entry: what must be kept as it was but stay in its place.
 *
 * The copies are made first, then the moves, all or none: when a copy or
 * a rename fails, what was copied is removed, what moved goes back and
 * the entry is removed. An entry is made when any named file exists, a
 * copied one included -- so a folder with nothing to move still keeps its
 * copies.
 * @param data_folder The data folder the files are in; the entry is made in its set-aside folder.
 * @param reason Why the files are set aside: its reasonWord() ends the entry's name.
 * @param moved_names Names relative to data_folder, renamed into the entry.
 * @param copied_names Names relative to data_folder, copied into the entry under their own names; the files stay.
 * @param when The time the entry's name is stamped with.
 * @param rename How each file is moved, and moved back; empty: QFile::rename(), as everywhere but a test.
 * @return The entry's name; std::nullopt when nothing was set aside (a failure, or none of the files exists).
 */
[[nodiscard]] std::optional<QString> moveKeepingCopies( const QString& data_folder, SetAsideReason reason, const QStringList& moved_names,
                                                        const QStringList& copied_names, const QDateTime& when, const RenameFunction& rename = {} );

/** @brief The entries of data_folder, oldest first: from their names and a stat of their files alone. A folder whose name is not one SetAside makes is not listed. */
[[nodiscard]] QList<SetAsideEntry> entries( const QString& data_folder );

/**
 * @brief Deletes one entry: the folder data_folder/set-aside/entry_name, and set-aside/ itself once empty.
 *
 * The path is built here from a name that must parse as an entry's, and
 * must still resolve inside set-aside/: a name with a separator or "..",
 * or an entry that is a link, is refused.
 * @return True when the entry is gone.
 */
[[nodiscard]] bool remove( const QString& data_folder, const QString& entry_name );

} // namespace SetAside

#endif // MM_SETASIDE_H
