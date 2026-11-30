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

#ifndef MM_FILETRANSFERPREPARER_H
#define MM_FILETRANSFERPREPARER_H

#include "FileTransferPreparationResult.h"

#include <QString>

/**
 * @class FileTransferPreparer
 * @brief Hashes a file about to be sent, in one read pass, and notes its size and last change.
 *
 * A single static, stateless function, meant to run off Core's own thread
 * via `QtConcurrent::run()`. **Deliberately never copies**: the person's
 * own file is read from where it is, every time it is served; its size
 * and last change, taken here, are what a later serve checks it against,
 * so an edited original is never sent under the hash of the one offered.
 */
class FileTransferPreparer
{
public:
  FileTransferPreparer() = delete;

  /**
   * @brief Hashes source_path and notes its size and last change; a file that changes during the read fails as Unreadable.
   * @param source_path The local file to send.
   * @return See FileTransferPreparationResult's own doc comment.
   */
  [[nodiscard]] static FileTransferPreparationResult prepare( const QString& source_path );
};

#endif // MM_FILETRANSFERPREPARER_H
