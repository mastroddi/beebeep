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

#ifndef MM_DATAFOLDERPATH_H
#define MM_DATAFOLDERPATH_H

#include "LocalIdentity.h"

#include <QString>

#include <functional>

/**
 * @namespace DataFolderPath
 * @brief Resolves the raw --data-folder command-line value into a real filesystem path.
 *
 * Exists for exactly one feature: an admin pointing --data-folder at a
 * shared network location and using the literal token "{account}" inside
 * it so every OS account gets its own subfolder there automatically --
 * e.g. `--data-folder=\\server\share\beebeep\{account}` -- which both gives
 * each user a stable identity across whichever machine they log into and
 * lets an admin back up the whole share centrally. Mirrors the legacy
 * codebase's AddAccountNameToDataFolder, but as an explicit placeholder
 * rather than an implicit suffix, and deliberately independent of any
 * portable-mode auto-detection (a separate, not-yet-built feature) --
 * this only ever acts on a --data-folder value the caller already gave.
 *
 * The account name substituted in is never trusted verbatim: an OS account
 * name is attacker-influenced on a shared network in a way a hardcoded
 * default folder never is (whoever can create/rename the OS account
 * controls the string), so it is put through sanitizeForPath() first --
 * an allow-list, not a deny-list, precisely so nothing resembling a path
 * separator, a ".." traversal segment, or a shell/control character can
 * ever reach the filesystem call that creates this directory.
 */
namespace DataFolderPath
{

/**
 * @brief Replaces every "{account}" occurrence in raw_data_folder with a sanitized OS account name, and checks the result's length.
 *
 * A raw_data_folder without the "{account}" token is returned unchanged
 * (after the length check) -- this is a no-op for every existing
 * --data-folder use, including an empty value (flag not given at all). One
 * with a null character fails: no system has such a folder.
 *
 * @param raw_data_folder The --data-folder value exactly as given on the command line.
 * @param error Cleared on success; set to a human-readable reason on failure. Must not be null.
 * @param detect_account_name Overridable for tests; defaults to LocalIdentity::detectOsAccount().accountName.
 * @return The resolved path on success; a default-constructed QString on failure (check *error, not the return value, for success/failure -- an empty resolved path, meaning --data-folder wasn't given at all, is a legitimate success case).
 */
[[nodiscard]] QString resolve( const QString& raw_data_folder, QString* error,
                                const std::function<QString()>& detect_account_name = []() { return LocalIdentity::detectOsAccount().accountName; } );

/**
 * @brief Strips raw_account_name down to a plain, safe single path component.
 *
 * Allow-list only: Unicode letters/digits plus '-', '_', '.', ' ' survive;
 * everything else (path separators, shell metacharacters, control
 * characters, anything else) is dropped outright, not escaped. Leading and
 * trailing spaces are trimmed and trailing dots are stripped afterward
 * (Windows rejects a path component ending in either -- this also reduces
 * a name that is exactly "." or ".." to empty, since such a name consists
 * entirely of dots, closing off any ".." traversal attempt). The result is
 * rejected -- returned as an empty QString -- if it ends up empty, or
 * matches a reserved Windows device name (CON, PRN, AUX, NUL, COM1-9,
 * LPT1-9) case-insensitively.
 *
 * Exposed separately from resolve() for its own direct, exhaustive test
 * coverage -- this is the one function actually responsible for the "no
 * injectable characters" guarantee.
 */
[[nodiscard]] QString sanitizeForPath( const QString& raw_account_name );

} // namespace DataFolderPath

#endif // MM_DATAFOLDERPATH_H
