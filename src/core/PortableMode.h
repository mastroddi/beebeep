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

#ifndef MM_PORTABLEMODE_H
#define MM_PORTABLEMODE_H

#include <QString>

/**
 * @namespace PortableMode
 * @brief Auto-detects a "run from a USB stick" data folder when --data-folder wasn't given.
 *
 * No command-line flag gates this (deliberately): if the folder
 * BeeBEEP's own executable lives in turns out to be genuinely writable,
 * a data subfolder named after the application ("beebeep-data",
 * "beebeep-relay-data") is used automatically; otherwise this is a no-op
 * and the caller falls through to today's platform-default behavior.
 * Both --data-folder and a beebeep.rc DataFolder/Path policy (see
 * RcPolicy.h) take precedence over this -- detect() is only ever
 * consulted once neither of those produced a value.
 *
 * Deliberately excluded on macOS/Android/iOS: an app bundle/package is
 * read-only and signed, so applicationDirPath() there is never a
 * meaningful "install location" a user could carry a whole data folder
 * next to.
 */
namespace PortableMode
{

/**
 * @brief Returns a usable portable-mode data folder, or empty if none applies.
 *
 * Probes QCoreApplication::applicationDirPath() itself (never the data
 * subfolder directly -- only once the parent is confirmed writable is
 * "<application name>-data" created inside it). On Windows, excluded
 * outright, by path name, whenever applicationDirPath() falls under
 * Program Files/Program Files
 * (x86)/the 64-bit ProgramW6432 location -- regardless of what the probe
 * itself reports: UAC file virtualization transparently redirects both a
 * process's writes *and its own later reads* of such a path to
 * %LOCALAPPDATA%\\VirtualStore, so a self-probe can never actually detect
 * that redirection from inside the same process, and silently "succeeding"
 * there would defeat the entire point of portability (VirtualStore is
 * per-user, per-machine).
 *
 * Requires a live QCoreApplication (or subclass) instance to already
 * exist -- meant to be called from SettingsFilePath::resolve(), never
 * before the application object is constructed.
 */
[[nodiscard]] QString detect();

} // namespace PortableMode

#endif // MM_PORTABLEMODE_H
