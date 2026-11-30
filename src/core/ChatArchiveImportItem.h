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

#ifndef MM_CHATARCHIVEIMPORTITEM_H
#define MM_CHATARCHIVEIMPORTITEM_H

#include "ChatArchive.h"
#include "ChatArchiveContent.h"
#include "ChatArchiveMedia.h"

#include <QList>
#include <QMetaType>

/**
 * @struct ChatArchiveImportItem
 * @brief One archive ready to be stored: what lists it, what it shows, and the media only it keeps.
 */
struct ChatArchiveImportItem
{
  ChatArchive archive;
  ChatArchiveContent content;
  QList<ChatArchiveMedia> media;
};

Q_DECLARE_METATYPE( ChatArchiveImportItem )

#endif // MM_CHATARCHIVEIMPORTITEM_H
