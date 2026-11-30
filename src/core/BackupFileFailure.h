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

#ifndef MM_BACKUPFILEFAILURE_H
#define MM_BACKUPFILEFAILURE_H

#include <QtGlobal>

/**
 * @brief Why a backup file could not be read. Local only, never stored.
 */
enum class BackupFileFailure : quint8
{
  None = 0,          /**< Read. */
  NotABackup = 1,    /**< The file does not begin as a backup does. */
  NewerFormat = 2,   /**< A format version above this build's: made by a newer BeeBEEP. */
  WrongPassword = 3, /**< The password check did not verify (or the header's salt or costs were altered). */
  Damaged = 4        /**< A tag, the digest, a size or the order of the entries is wrong, or the file ends early or goes on after its end. */
};

#endif // MM_BACKUPFILEFAILURE_H
