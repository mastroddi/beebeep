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

#ifndef MM_BACKUPRESTORERESULT_H
#define MM_BACKUPRESTORERESULT_H

#include <QtGlobal>

/**
 * @brief How a restore, or one of its steps, ended; every value but Done has its sentence in the window.
 *
 * Never crosses a version boundary (the window and Core of one build), so
 * no sentinel; explicit values all the same, for the logs.
 */
enum class BackupRestoreResult : quint8
{
  Done = 0,           /**< The step went through. */
  Damaged = 1,        /**< The file is not a backup, is damaged, or holds what our export never writes: "This file is damaged or is not a BeeBEEP backup." */
  NewerBuild = 2,     /**< A newer file format, or a database whose minimum reader is above this build: the NewerBuild words. */
  WrongPassword = 3,  /**< The password check did not verify: not final, another password may be tried. */
  NotEnoughSpace = 4, /**< Refused before anything was written: neededBytes() on the data folder's volume. */
  Failed = 5,         /**< Past the marker, a cause the person cannot act on (a rename refused, the secrets not written): everything put back, the marker telling the next start. */
  FailedNothingMoved = 6 /**< A cause the person cannot act on before the marker (a copy not written, the marker not written, no restore waiting): nothing in the data folder moved, so the start goes on; the words of Failed. */
};

#endif // MM_BACKUPRESTORERESULT_H
