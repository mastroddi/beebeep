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

#ifndef MM_LOCALSOCKETPATH_H
#define MM_LOCALSOCKETPATH_H

#include <QString>

/**
 * @namespace LocalSocketPath
 * @brief Where a local socket of ours may live on this machine: the user's private runtime folder, and the length a Unix socket path takes.
 *
 * Shared by the console's socket (ConsoleSocketPlace) and the plugin
 * bridge's (PluginBridgeServer), so the bound and the folder are decided
 * once. **Deliberately answers only**: what each does when the answer is
 * "no runtime folder" or "too long" is its own -- the console refuses at
 * start, the bridge falls back to a bare name.
 */
namespace LocalSocketPath
{

/**
 * @brief The longest socket path, in bytes, a caller may bind: under sun_path's 104 bytes on macOS and 108 on Linux, with room for the terminating zero.
 */
inline constexpr int c_maxPathBytes = 100;

/** @brief The longest folder, in bytes, a socket may be bound in: c_maxPathBytes less Qt's detour, `/XXXXXX/s` (fits()). */
inline constexpr int c_maxFolderBytes = c_maxPathBytes - 9;

/**
 * @brief True when a socket at path can be bound with `UserAccessOption`: path fits c_maxPathBytes and its folder c_maxFolderBytes, in UTF-8.
 *
 * **The detour**: with an access option QLocalServer binds first at
 * `<folder>/XXXXXX/s` (a temporary folder beside the socket) and then
 * renames the socket into place -- measured with Qt 6.12 on Linux, where a
 * 100-byte path with a one-letter name failed and a 103-byte one with a
 * ten-letter name bound. So the folder counts nine bytes longer than it
 * is, whatever the socket's own name.
 */
[[nodiscard]] bool fits( const QString& path );

/**
 * @brief The user's private runtime folder (QStandardPaths::RuntimeLocation); empty when Qt cannot give one.
 *
 * Linux: `$XDG_RUNTIME_DIR` (`/run/user/<uid>`, 0700), or Qt's own
 * `/tmp/runtime-<user>` 0700 when it is unset; empty when that folder
 * belongs to someone else. macOS: `~/Library/Application Support`, private
 * because `~/Library` is 0700. Windows: the user's profile folder (a
 * named pipe needs none).
 */
[[nodiscard]] QString runtimeFolder();

/**
 * @brief The name a QLocalServer of ours listens on for token: `<runtimeFolder()>/<token>` when that path fits(), the bare token otherwise.
 *
 * A bare name goes to QDir::tempPath(), whose length the person's TMPDIR
 * decides; the runtime folder is short and the user's own. **Deliberately
 * the bare token on Windows**, where a named pipe has neither a folder nor
 * a length to fear.
 */
[[nodiscard]] QString serverName( const QString& token );

} // namespace LocalSocketPath

#endif // MM_LOCALSOCKETPATH_H
