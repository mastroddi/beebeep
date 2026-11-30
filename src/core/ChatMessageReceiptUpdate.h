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

#ifndef MM_CHATMESSAGERECEIPTUPDATE_H
#define MM_CHATMESSAGERECEIPTUPDATE_H

#include "ChatMessageReceiptSummary.h"
#include "CoreTypes.h"

#include <QMetaType>
#include <QUuid>

/**
 * @struct ChatMessageReceiptUpdate
 * @brief One own message whose copy for one recipient the database just changed: what it answers a read acknowledgment or the waiting term with.
 *
 * The message's summary is read from its recipients' rows by its key --
 * no message is decrypted -- so the change can be announced whole
 * (Core::chatMessageReceiptChanged()) without the message in memory.
 */
struct ChatMessageReceiptUpdate
{
  QUuid messageUuid;
  VNumber groupId{ ID_INVALID };
  VNumber recipientId{ ID_INVALID };
  ChatMessageReceiptSummary summary;
};

Q_DECLARE_METATYPE( ChatMessageReceiptUpdate )

#endif // MM_CHATMESSAGERECEIPTUPDATE_H
