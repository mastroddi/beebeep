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

#ifndef MM_CHATMESSAGERECEIPTSUMMARY_H
#define MM_CHATMESSAGERECEIPTSUMMARY_H

#include "ChatMessage.h"

#include <QMetaType>

/**
 * @struct ChatMessageReceiptSummary
 * @brief Where an own message stands with all its recipients: its overall state and the counts -- what a receipt's signal says besides the one recipient that moved.
 *
 * **The whole answer, not a delta**: a listener (the chat list, the
 * console) learns from the last receipt alone whether everybody has read
 * the message, without assembling the earlier ones.
 */
struct ChatMessageReceiptSummary
{
  ChatMessage::ReceiptState overallState{ ChatMessage::ReceiptState::Pending };
  int recipientCount{ 0 };
  int deliveredCount{ 0 }; /**< Delivered or Read. */
  int readCount{ 0 };

  /** @brief The summary of message's own receipts, the local user's never counted. */
  [[nodiscard]] static ChatMessageReceiptSummary of( const ChatMessage& message )
  {
    ChatMessageReceiptSummary summary;
    summary.overallState = message.overallState();
    for( VNumber recipient_id : message.recipients() )
    {
      if( recipient_id == ID_LOCAL_USER )
        continue;
      ++summary.recipientCount;
      const ChatMessage::ReceiptState state = message.recipientState( recipient_id );
      if( state == ChatMessage::ReceiptState::Delivered || state == ChatMessage::ReceiptState::Read )
        ++summary.deliveredCount;
      if( state == ChatMessage::ReceiptState::Read )
        ++summary.readCount;
    }
    return summary;
  }
};

Q_DECLARE_METATYPE( ChatMessageReceiptSummary )

#endif // MM_CHATMESSAGERECEIPTSUMMARY_H
