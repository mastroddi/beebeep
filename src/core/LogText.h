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


#ifndef MM_LOGTEXT_H
#define MM_LOGTEXT_H

#include <QByteArray>
#include <QString>
#include <QUuid>

/**
 * @namespace LogText
 * @brief A peer's words in a log line: never a line of their own, never a forged one.
 *
 * A name, a group's name, a host name come from the network. Printed raw
 * (qPrintable()), a line break in one writes a line that looks like any
 * other, a terminal's escape sequence takes over whoever follows the log
 * live, and a right-to-left override turns the line round as it is read.
 * quoted() is for each such string where it is logged; escaped() is what
 * the log's own handler applies to every message, so a string a log line
 * forgot to quote still stays on its line.
 *
 * A file a person sent or received is never named in a log: file() says
 * which transfer it is, path() which kind of folder it is in. Our own
 * files (the settings, the database, the log) keep their path through
 * ownPath(), with only the home folder hidden, so a report still says
 * which folder a start used.
 */
namespace LogText
{

/** @brief The longest stretch of a peer's text quoted(), in UTF-16 units: a name, never a page of it. */
inline constexpr int c_maxQuotedCharacters = 120;

/**
 * @brief text with every control character written as an escape: `\n` `\r` `\t`, `\xNN` for the other C0 and C1 ones and DEL, `\uNNNN` for
 * Unicode's line and paragraph separators and the bidirectional controls.
 *
 * Nothing else changes: an ordinary line, a path with backslashes, a name
 * in any script are left as they are.
 */
[[nodiscard]] QString escaped( const QString& text );

/**
 * @brief text as one quoted field of a log line: escaped(), with '"' and '\\' escaped too, between double quotes, cut after c_maxQuotedCharacters.
 *
 * A cut text says how long it was: `"aaa..."... (500 characters)`.
 */
[[nodiscard]] QString quoted( const QString& text );

/** @brief The folders path() names by their kind; set once they are known, read by every thread that logs. */
enum class Folder
{
  Data,      ///< BeeBEEP's data folder: the settings, the database, the caches
  Downloads  ///< where received files go
};

/**
 * @brief Registers folder's path for path() (an empty one forgets it); safe from any thread.
 *
 * **Deliberately a registry, not a parameter of path()**: the 5.x engine's
 * classes and the UI's helpers do not know Core's folders, and the log
 * itself is the process's own.
 */
void setFolder( Folder folder, const QString& folder_path );

/**
 * @brief A person's file in a log line: `file 3f2a9c1e (.pdf, 245760 bytes)`, never its name.
 *
 * The first 8 hex digits of transfer_id, the extension as extension() says,
 * the size when it is known (size < 0 leaves it out). transfer_id null gives
 * `file -`.
 */
[[nodiscard]] QString file( const QUuid& transfer_id, const QString& file_name, qint64 size = -1 );

/**
 * @brief file_name's extension for a log: lower-case `.pdf`, `no extension`, or `.?` when it is not 1-8 ASCII letters and digits.
 *
 * A peer chooses the name: a long or odd "extension" could carry a name of its own.
 */
[[nodiscard]] QString extension( const QString& file_name );

/**
 * @brief A person's file or folder in a log line as its folder's kind, a star for its name and its extension: `<downloads>`, a slash, `*.pdf`.
 *
 * The kinds: `<downloads>`, `<data>`, `<temp>`, `<home>`, `<elsewhere>`; a
 * name with no extension is the star alone.
 *
 * The roots are the registered Data and Downloads folders, QDir::tempPath()
 * and QDir::homePath(); the longest that holds the path wins, so a
 * Downloads inside the home folder is `<downloads>`. Nothing below the
 * root is kept but the last part's extension: a folder a person chose can
 * carry names. The root itself is its kind alone (`<downloads>`); an empty
 * path is `<none>`.
 */
[[nodiscard]] QString path( const QString& file_path );

/**
 * @brief One of BeeBEEP's own files or folders in a log line: the home folder written `<home>`, the rest kept.
 *
 * `/Users/<name>/Library/Application Support/net.beebeep.beebeep/beebeep6.ini`
 * becomes `<home>/Library/Application Support/net.beebeep.beebeep/beebeep6.ini`;
 * `D:/BeeBEEP/beebeep6.ini` on a stick stays as it is. Never for a person's
 * file: that is path().
 */
[[nodiscard]] QString ownPath( const QString& file_path );

/**
 * @brief text with every occurrence of the home folder written `<home>`, with either separator or with backslashes doubled as QDebug quotes a string: what the log's handler applies to every message.
 *
 * The net under ownPath(): a reason built with one of our paths inside it
 * (a refused rc file, a 5.x file that cannot be opened) also reaches the
 * screen or the console, so it keeps its path there and loses only the
 * account's name in the log. A home folder that is a root ("/") is left
 * alone.
 */
[[nodiscard]] QString homeHidden( const QString& text );

/**
 * @brief text with every address that carries a person's data cut after its beginning, to the end of its line: `image://localpicture/<hidden>`.
 *
 * What the log's handler applies to every message, and what a support or a
 * crash file applies again to each line of a log, which an earlier version
 * may have written. Qt writes on its own the address of a picture it
 * cannot draw, and some addresses hold a file's path or a person's name:
 * the list is in the .cpp, one for all, and an image provider that gets
 * such an address enters it.
 *
 * **Deliberately to the end of the line**: an address is written with its
 * blanks decoded, so where it ends cannot be told from the text after it.
 */
[[nodiscard]] QString addressesHidden( const QString& text );

/** @brief The same for a line of a log file, as its bytes. */
[[nodiscard]] QByteArray addressesHidden( const QByteArray& line );

} // namespace LogText

#endif // MM_LOGTEXT_H
