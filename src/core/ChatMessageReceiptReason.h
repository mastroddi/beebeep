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

#ifndef MM_CHATMESSAGERECEIPTREASON_H
#define MM_CHATMESSAGERECEIPTREASON_H

#include <QMetaType>
#include <QtGlobal>

/**
 * @brief Why one recipient's copy of an own message changed state, when the state alone does not say it -- carried by Core::chatMessageReceiptChanged().
 *
 * Only a Failed copy has a reason; every other state carries None. The
 * values are compared across a version boundary by the console's words,
 * so they are explicit and only ever appended.
 */
enum class ChatMessageReceiptReason : quint8
{
  None = 0,               /**< A receipt the peer sent, or our own dispatch: the state says it all. */
  NotDeliveredInTime = 1, /**< A copy to the room of whoever is online now still unacknowledged at its deadline. */
  WaitedTooLong = 2,      /**< A copy still undelivered past the waiting term, counted in active days. */
  RecipientHidden = 3,    /**< A copy owed to a user the inactive-user sweep hid. */
  NumChatMessageReceiptReasons
};

Q_DECLARE_METATYPE( ChatMessageReceiptReason )

#endif // MM_CHATMESSAGERECEIPTREASON_H
