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

#ifndef MM_CHATARCHIVELINK_H
#define MM_CHATARCHIVELINK_H

#include <QByteArray>
#include <QString>

/**
 * @brief What a link of an archived chat is, and the local path it names: pure functions, for the import and the viewer alike.
 *
 * The forms are those the old 5.x client wrote: `file://` with the path
 * unescaped (spaces and dashes as they are), `beeshowfileinfolder:` with the
 * path, a bare absolute path on a thumbnail, `beevoicemessage:` with the
 * cached recording's path, and whatever the person wrote (`https://`...).
 * The import adds one of its own, `archive-voice:<hash>`, for a recording
 * it copied into `beecache.db`.
 */
namespace ChatArchiveLink
{

/** @brief What clicking a link does; never persisted. */
enum class Kind
{
  None,       ///< Not a link the archive keeps: nothing happens.
  External,   ///< `http`, `https`, `mailto`, `ftp`: handed to the system.
  LocalFile,  ///< `file://` or a bare absolute path: opened when it still exists.
  Folder,     ///< `beeshowfileinfolder:`: the file's folder, or its parent when the file is gone.
  Voice,      ///< `archive-voice:`: played from `beecache.db`.
  MissingVoice, ///< `beevoicemessage:` with a path: a recording the import found no more.
  NetworkPath ///< A file or folder on another computer (isNetworkPath()): never touched before the person says so.
};

/** @return What link is. */
[[nodiscard]] Kind classify( const QString& link );

/** @return True if text is an absolute local path with no scheme: `/...`, `C:\...`, `C:/...`, `\\host\...`. */
[[nodiscard]] bool isBareAbsolutePath( const QString& text );

/**
 * @brief True if link names a file or folder on another computer: `\\host\...`, `//host/...`, `\\?\UNC\...`, `\\.\...`, `file://host/...` (a host that is not localhost), `smb:`, `cifs:`, `afp:`, `nfs:`.
 *
 * **Why it matters**: on Windows merely asking whether such a path exists
 * opens a connection to that host, which is handed the person's sign-in
 * (an NTLM exchange). So a network path is never touched -- no exists(), no
 * open -- before the person says so. The forms are read as written and
 * percent-decoded, the same for the old `beeshowfileinfolder:` and
 * `beevoicemessage:`.
 */
[[nodiscard]] bool isNetworkPath( const QString& link );

/**
 * @brief The computer a network path names (isNetworkPath()), as the question before opening it shows it: `\\host\share` gives `host`.
 *
 * Read from the text alone, never resolved. The `\\?\UNC\` and `\\.\` prefixes are passed over, so the
 * host is the one the system would reach; `\\.\` or `\\?\` with no UNC name this computer, given as `.`.
 * @return Empty when link is not a network path.
 */
[[nodiscard]] QString networkHost( const QString& link );

/**
 * @brief The local path a `file://`, `beeshowfileinfolder:`, `beevoicemessage:` link or a bare path names.
 *
 * Percent-escapes are decoded (the old client wrote paths through
 * `QUrl::toString()`, which keeps spaces as they are but escapes `%`), and
 * a drive letter loses the slash a URL puts before it (`/C:/` -> `C:/`).
 * Decoded before anything else, in the order isNetworkPath() decodes.
 * **Never a path that starts with two separators**, before or after
 * cleaning: whatever the spelling, that is another computer or a device.
 * @return The path, cleaned with QDir::cleanPath(); empty for any other link, or one that would leave this computer.
 */
[[nodiscard]] QString localPath( const QString& link );

/** @return The `archive-voice:` link for a recording's SHA-256. */
[[nodiscard]] QString voiceLink( const QByteArray& content_hash );

/** @return The SHA-256 an `archive-voice:` link names; empty for any other link or a malformed hash. */
[[nodiscard]] QByteArray voiceHash( const QString& link );

} // namespace ChatArchiveLink

#endif // MM_CHATARCHIVELINK_H
