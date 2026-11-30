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

#ifndef MM_LEGACYCHATARCHIVEREQUEST_H
#define MM_LEGACYCHATARCHIVEREQUEST_H

#include <QDateTime>
#include <QHash>
#include <QSet>
#include <QString>
#include <QUuid>

/**
 * @struct LegacyChatArchiveRequest
 * @brief What LegacyChatArchiveBuilder::build() needs, gathered on the main thread so the build can run on any other.
 *
 * The links come from what the same import brought: the old client kept a
 * private chat under its peer's nickname and a group chat under the group's
 * name, and kept both current itself through renames.
 */
struct LegacyChatArchiveRequest
{
  /**
   * @brief The most media bytes one import reads before anything is stored: past it, a file is left where it is, as missing.
   *
   * **Deliberately a total, not only a per-file bound**: every file is held in
   * memory until the archives are stored, so a crafted folder naming a
   * thousand files of LegacyChatArchiveBuilder::c_maxMediaFileBytes would
   * otherwise exhaust memory before the low-disk check is reached. A real
   * 5.x installation holds a few hundred megabytes of thumbnails and
   * recordings at most.
   */
  static constexpr qint64 c_maxMediaBytesPerImport = 1024LL * 1024 * 1024;

  QString savedChatsFilePath; ///< The file to read: `beebeep.dat` or `beebeep.bak` (LegacySavedChatsReader::chooseFile()).
  QString dataFolderPath;     ///< The old data folder: the archives' origin, and where the old cache is.
  QString programVersion;     ///< The old `[Version] Program`.
  int settingsVersion = 0;    ///< The old `[Version] Settings`, which decides the strings' decoding.
  QDateTime importedAt;       ///< UTC, the same for every archive of one import.
  qint64 maxMediaBytes = c_maxMediaBytesPerImport; ///< The budget build() keeps to: c_maxMediaBytesPerImport unless a test sets less.

  QHash<QString, QUuid> userLinks;  ///< An imported contact's old nickname -> its uuid.
  QHash<QString, QUuid> groupLinks; ///< An imported group's name -> its uuid.
  QSet<QString> ambiguousNames;     ///< Names two contacts or two groups shared: never linked.
};

#endif // MM_LEGACYCHATARCHIVEREQUEST_H
