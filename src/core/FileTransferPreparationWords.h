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

#ifndef MM_FILETRANSFERPREPARATIONWORDS_H
#define MM_FILETRANSFERPREPARATIONWORDS_H

#include "FileTransferPreparationResult.h"
#include "TranslatableText.h"

#include <QString>

/**
 * @namespace FileTransferPreparationWords
 * @brief What the person reads when a file could not be prepared for sending: one sentence per FileTransferPreparationResult::Failure.
 *
 * **Deliberately apart from errorMessage**: the preparer's own words are
 * the log's, in English and per step; the person reads which file, and
 * whether it is the file or the disk, in their language.
 */
namespace FileTransferPreparationWords
{

/** @brief failure's sentence naming file_name; empty for Failure::None. */
[[nodiscard]] TranslatableText reasonFor( FileTransferPreparationResult::Failure failure, const QString& file_name );

/**
 * @brief A voice note that could not be sent, whatever the failure: its recording could not be read, or the vault declined it.
 *
 * **Deliberately no name**: a voice note's file name is BeeBEEP's own
 * ("voice-<id>.ogg") and means nothing to the person.
 */
[[nodiscard]] TranslatableText voiceMessageNotSent();

} // namespace FileTransferPreparationWords

#endif // MM_FILETRANSFERPREPARATIONWORDS_H
