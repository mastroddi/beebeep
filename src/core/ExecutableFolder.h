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

#ifndef MM_EXECUTABLEFOLDER_H
#define MM_EXECUTABLEFOLDER_H

#include <QString>

/**
 * @namespace ExecutableFolder
 * @brief The folder of the running executable, asked of the system -- before any application object exists, too.
 *
 * QCoreApplication::applicationDirPath() needs the application object;
 * the data folder is resolved before it is made (CoreBootstrap::
 * resolveDataFolder()), and the rc it reads may sit beside the
 * executable. **Deliberately not argv[0]**: a program started through
 * the PATH gets its bare name there.
 */
namespace ExecutableFolder
{

/** @brief The running executable's folder, absolute, symbolic links resolved; QCoreApplication's answer where the system gives none. Empty only when neither can say. */
[[nodiscard]] QString path();

} // namespace ExecutableFolder

#endif // MM_EXECUTABLEFOLDER_H
