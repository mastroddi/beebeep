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

#ifndef MM_SAVEDFILEIDENTITY_H
#define MM_SAVEDFILEIDENTITY_H

#include "CoreTypes.h"

#include <QString>

/**
 * @class SavedFileIdentity
 * @brief What tells a received file, saved where it was saved, from another file put at the same path since.
 *
 * Three facts, taken when the download is renamed into its place and kept
 * on its row: the size, the last change and the file's id on its volume
 * (Windows: the volume's serial and the file's id, `FILE_ID_INFO`;
 * elsewhere: `st_dev` and `st_ino`). A file moved away and another put at
 * its path, or the same file written over, differs in at least one.
 *
 * **Deliberately judged together, never the id alone**: a file system may
 * give a deleted file's id to the next one (an inode is reused on Linux),
 * so the id only narrows; the size and the last change narrow further,
 * and what must be sure (the dedup's "already received") hashes the bytes
 * again besides.
 *
 * **A fact not known is not judged**: a row saved before these were kept,
 * or a volume that gives no id, has 0 or an empty id, and is judged by the
 * size alone, as before.
 */
class SavedFileIdentity
{
public:
  SavedFileIdentity() = delete;

  /** @brief The file's id on its volume as text; empty when it cannot be read (no such file, a volume that gives none). */
  [[nodiscard]] static QString fileIdOf( const QString& path );

  /** @brief The file's last change in ms since the epoch (UTC); 0 when path is not a file. */
  [[nodiscard]] static qint64 modifiedMsecsOf( const QString& path );

  /**
   * @brief True while path is a file of size bytes whose last change and id are still those given.
   * @param path The saved file.
   * @param size Its size in bytes when it was saved.
   * @param modified_msecs 0: not known, not judged.
   * @param file_id Empty: not known, not judged.
   */
  [[nodiscard]] static bool isStillTheSavedFile( const QString& path, FileSizeType size, qint64 modified_msecs, const QString& file_id );
};

#endif // MM_SAVEDFILEIDENTITY_H
