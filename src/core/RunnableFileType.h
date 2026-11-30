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

#ifndef MM_RUNNABLEFILETYPE_H
#define MM_RUNNABLEFILETYPE_H

#include <QString>

/**
 * @namespace RunnableFileType
 * @brief Whether a received file is one a system runs or installs when it is opened: asked before it opens.
 *
 * One table of suffixes that **run or install** something on one of the
 * systems BeeBEEP runs on -- programs, scripts, installers, shortcuts and
 * links, disk images and packages, the shell's own search and settings
 * files. **On every platform**: a file received on Linux may be copied to a
 * Windows share, and a peer's file is judged the same on every receiver.
 *
 * **Read from the file as saved, never from the sender's MIME type**: the
 * sender writes that. The last suffix only, as the system reads it
 * (a.pdf.exe runs, a.exe.pdf does not), case-insensitive, trailing dots and
 * spaces dropped first (Windows drops them: "a.exe." is a.exe).
 */
namespace RunnableFileType
{

/** @brief True when opening file_path would run or install something (see the namespace). */
[[nodiscard]] bool isRunnable( const QString& file_path );

} // namespace RunnableFileType

#endif // MM_RUNNABLEFILETYPE_H
