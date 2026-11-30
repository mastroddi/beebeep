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

#ifndef MM_FORWARDEDATTACHMENTORIGIN_H
#define MM_FORWARDEDATTACHMENTORIGIN_H

#include "CoreTypes.h"

#include <QByteArray>
#include <QString>

/**
 * @struct ForwardedAttachmentOrigin
 * @brief What makes a file offer a forward: whose it was, and what the original called it -- Core::sendFile().
 *
 * **Deliberately the name and the type carried, not read from the path**: the bytes may come from a received file the
 * system renamed to avoid a clash, or from the vault, which has no name. Both stay empty for a copy
 * made for the offer (reduced, converted), which has its own.
 */
struct ForwardedAttachmentOrigin
{
  VNumber senderId{ ID_INVALID };  /**< The original's sender, a local id. */
  QString senderName;              /**< Their name at forward time: a snapshot for a sender never met. */
  QString fileName;                /**< The original's name; empty keeps the file's own. */
  QString mimeType;                /**< The original's type; empty reads it from the file. */
  QByteArray expectedContentHash;  /**< The original's hash, empty for a copy made for the offer: a file that changed since is not that message. */
};

#endif // MM_FORWARDEDATTACHMENTORIGIN_H
