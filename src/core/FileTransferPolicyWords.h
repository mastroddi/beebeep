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

#ifndef MM_FILETRANSFERPOLICYWORDS_H
#define MM_FILETRANSFERPOLICYWORDS_H

#include "TranslatableText.h"

#include <QString>

/**
 * @namespace FileTransferPolicyWords
 * @brief What the person reads when the administrator's file types refuse a file here, sending or receiving.
 */
namespace FileTransferPolicyWords
{

/** @brief "PDF files cannot be transferred on this computer.", the extension of file_name upper case; its own sentence for a file without one. */
[[nodiscard]] TranslatableText refusedHere( const QString& file_name );

/** @brief "PDF files cannot be transferred on Massimo's computer.": one's own file_name refused by peer_name's administrator; its own sentence for a file without an extension. */
[[nodiscard]] TranslatableText refusedThere( const QString& file_name, const QString& peer_name );

} // namespace FileTransferPolicyWords

#endif // MM_FILETRANSFERPOLICYWORDS_H
