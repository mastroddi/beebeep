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

#ifndef MM_FILETRANSFERPOLICY_H
#define MM_FILETRANSFERPOLICY_H

#include <QString>
#include <QStringList>

/**
 * @struct FileTransferPolicy
 * @brief The administrator's `[FileTransfer] AllowedExtensions` in beebeep.rc: which files may be sent and received on this computer.
 *
 * Without a list every file is allowed. With one, a file is allowed when
 * its extension -- what follows the last dot, any case -- is in it, or
 * when it has none and the list holds `*.` (as Windows' `dir *.` names
 * the files without an extension).
 */
struct FileTransferPolicy
{
  bool restricted{ false };      /**< A list is set: only its files are allowed. */
  QStringList extensions;        /**< Lower case, no dot, each once, in the list's order. */
  bool allowsNoExtension{ false }; /**< `*.` is in the list. */

  /** @brief Whether file_name may be sent or received here. */
  [[nodiscard]] bool allows( const QString& file_name ) const;
};

#endif // MM_FILETRANSFERPOLICY_H
