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

#ifndef MM_FILETRANSFERPREPARATIONRESULT_H
#define MM_FILETRANSFERPREPARATIONRESULT_H

#include "CoreTypes.h"
#include "VaultKind.h"

#include <QByteArray>
#include <QMetaType>
#include <QString>

#include <optional>

/**
 * @struct FileTransferPreparationResult
 * @brief Outcome of FileTransferPreparer::prepare() -- see that class's own doc comment.
 *
 * Plain data holder with no invariants of its own to protect. `ok` is
 * the only field a caller must check first -- every other field is
 * meaningless (default-valued) when `ok` is false, the same "check the
 * flag, not a derived condition" idiom `ChatMessageSaveOutcome`
 * already established.
 */
struct FileTransferPreparationResult
{
  /**
   * @brief What went wrong, as the person is told it: errorMessage keeps the log's own words.
   *
   * **Deliberately two**: a person's file is never copied, so the one
   * thing that can go wrong with it is reading it; NoSpace is the vault's,
   * declining a file BeeBEEP made. Never on the wire, never stored.
   */
  enum class Failure
  {
    None,       /**< ok is true. */
    Unreadable, /**< The source could not be opened or read, or changed while it was read. */
    NoSpace     /**< A file BeeBEEP made could not be put in the vault: most often a full disk. */
  };

  bool ok{ false };
  QByteArray contentHash;      /**< SHA-256 of the complete file; empty unless ok. */
  FileSizeType fileSize{ 0 };
  qint64 modifiedMsecs{ 0 };   /**< The file's last change (ms since the epoch, UTC) when it was hashed: with fileSize, what a later send checks the original against. */
  QString resolvedLocalPath;   /**< Where the bytes are served from: the original itself; empty for a file BeeBEEP made. */
  QString sourcePath;          /**< The path prepare() was given: the original the person chose; empty for a file BeeBEEP made. */
  std::optional<VaultKind> vaultKind; /**< Set for a file BeeBEEP made: its bytes are in the vault under contentHash, served from there. */
  Failure failure{ Failure::None }; /**< Set only when !ok. */
  QString errorMessage;        /**< The log's reason, in English, set only when !ok. */
};

Q_DECLARE_METATYPE( FileTransferPreparationResult )

#endif // MM_FILETRANSFERPREPARATIONRESULT_H
