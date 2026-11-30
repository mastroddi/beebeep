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

#ifndef MM_CHATMESSAGEWITHDRAWALREASON_H
#define MM_CHATMESSAGEWITHDRAWALREASON_H

#include <QMetaType>
#include <QtGlobal>

/**
 * @brief Why copies of an own message were withdrawn -- carried by Core::chatMessageRecipientsWithdrawn().
 *
 * A withdrawn copy will not be sent and no longer counts among the
 * message's recipients. Explicit values, only ever appended: the console
 * names them.
 */
enum class ChatMessageWithdrawalReason : quint8
{
  OutOfSight = 0,        /**< The recipients are members of the group the local user no longer sees (circles). */
  InvitationExpired = 1, /**< The message was a plugin session's invitation, and the invitation expired. */
  DeletedBySender = 2,   /**< The local user deleted the message before these copies left: for them only ("delete for me") or for everyone. */
  NumChatMessageWithdrawalReasons
};

Q_DECLARE_METATYPE( ChatMessageWithdrawalReason )

#endif // MM_CHATMESSAGEWITHDRAWALREASON_H
