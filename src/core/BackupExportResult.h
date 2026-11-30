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

#ifndef MM_BACKUPEXPORTRESULT_H
#define MM_BACKUPEXPORTRESULT_H

#include <QtGlobal>

/**
 * @brief How an export ended; every value but Cancelled has its sentence in the window.
 *
 * Never crosses a version boundary (the window and Core of one build), so
 * no sentinel; explicit values all the same, for the logs.
 */
enum class BackupExportResult : quint8
{
  Done = 0,           /**< The file is whole at its name. */
  Cancelled = 1,      /**< The person cancelled: nothing left, no sentence. */
  NotEnoughSpace = 2, /**< Refused before anything was written: neededBytes() on the volume that lacks it. */
  WriteFailed = 3,    /**< The target could not be written, or went while writing: nothing left at its name. */
  CopyFailed = 4      /**< A database copy, the sweep of the copies' folder, or the reading of the keys failed. */
};

#endif // MM_BACKUPEXPORTRESULT_H
