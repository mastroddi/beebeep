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

#ifndef MM_BACKUPENTRYKIND_H
#define MM_BACKUPENTRYKIND_H

#include <QtGlobal>

/**
 * @brief What an entry of a backup file holds -- part of the stored format: explicit values, append-only.
 *
 * **A reader skips a kind it does not know**, still checking its chunks:
 * a later build grows the file by new kinds, never by changing one.
 */
enum class BackupEntryKind : quint8
{
  End = 0,            /**< The file's last entry: sealed, one empty chunk; unsealed, the SHA-256 of every byte before it. */
  MainDatabase = 1,   /**< beebeep.db's copy. */
  CacheDatabase = 2,  /**< beecache.db's copy. */
  LegacyDatabase = 3, /**< beelegacy.db's copy. */
  Avatar = 4,         /**< The profile's picture. */
  Settings = 5,       /**< The settings that travel. */
  Secrets = 6,        /**< The secrets that travel. */
  Info = 7,           /**< The file's first entry: BackupInfoPayload. */
  NumBackupEntryKinds /**< Sentinel: the kinds this build knows are below it. */
};

#endif // MM_BACKUPENTRYKIND_H
