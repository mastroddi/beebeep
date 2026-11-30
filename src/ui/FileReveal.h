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

#ifndef MM_FILEREVEAL_H
#define MM_FILEREVEAL_H

#include <QString>

/**
 * @namespace FileReveal
 * @brief Shows a file in the system's file manager, selected: the one place that asks a platform to do it.
 */
namespace FileReveal
{

/**
 * @brief Opens the folder of path with path selected; the folder alone where the system offers no selection.
 * @param path A file's full path.
 * @return True when the request was handed to the system. On Linux the file
 *         manager answers later: true means asked, and a refusal or no answer
 *         in time opens the folder then, without telling the caller.
 *
 * Never blocks the calling (GUI) thread waiting for a file manager.
 */
bool show( const QString& path );

} // namespace FileReveal

#endif // MM_FILEREVEAL_H
