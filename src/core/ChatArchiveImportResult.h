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

#ifndef MM_CHATARCHIVEIMPORTRESULT_H
#define MM_CHATARCHIVEIMPORTRESULT_H

#include <QMetaType>
#include <QString>

/**
 * @struct ChatArchiveImportResult
 * @brief What an import of archives did, for the person (the import screen, the snackbar) and the console.
 */
struct ChatArchiveImportResult
{
  QString sourceFilePath;  ///< The file the archives were read from.
  QString programVersion;  ///< The version of the program that wrote it, e.g. "5.9.2".
  QString error;           ///< Why nothing was imported; empty when the file was read.
  int chatsRead = 0;       ///< Chats with at least one entry in the file.
  int added = 0;           ///< Archives stored now.
  int alreadyHere = 0;     ///< Archives an earlier import had stored already.
  int declined = 0;        ///< Archives not stored for lack of disk space (or a write failure): a later import tries them again.
  int linked = 0;          ///< Of those read, the ones linked to a chat here.
  int mediaCopied = 0;     ///< Thumbnails and voice messages copied from the old cache.
  int mediaMissing = 0;    ///< Thumbnails and voice messages the old cache no longer had.
};

Q_DECLARE_METATYPE( ChatArchiveImportResult )

#endif // MM_CHATARCHIVEIMPORTRESULT_H
