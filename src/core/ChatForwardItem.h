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

#ifndef MM_CHATFORWARDITEM_H
#define MM_CHATFORWARDITEM_H

#include "ChatTextFormat.h"
#include "CoreTypes.h"

#include <QString>
#include <QUuid>

/**
 * @struct ChatForwardItem
 * @brief One message to forward: its text or its attachment, its original sender and the format it keeps -- Core::forwardChatMessages().
 *
 * **Deliberately bare camelCase fields**: a plain data holder.
 */
struct ChatForwardItem
{
  QString text;
  VNumber forwardedFromSenderId{ ID_INVALID }; /**< The original's sender, a local id. */
  QString forwardedFromSenderName;            /**< Their name at forward time: a snapshot for a sender never met. */
  ChatTextFormat textFormat;                  /**< A forwarded code stays code, in its language. */
  QUuid attachmentMessageUuid;                /**< The original message, when what is forwarded is its file or voice note; null for a text. */
  bool isVoiceMessage{ false };               /**< attachmentMessageUuid is a voice note: its bytes are in the vault, Core's alone. */
};

#endif // MM_CHATFORWARDITEM_H
