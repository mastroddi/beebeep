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

#ifndef MM_SMARTMESSAGECHANGE_H
#define MM_SMARTMESSAGECHANGE_H

#include "ChatMessage.h"
#include "MessageChangeConfig.h"
#include "VNumberSet.h"

#include <QDateTime>
#include <QMetaType>
#include <QString>

/**
 * @class SmartMessageChange
 * @brief Decides whether the local user may edit an own message or delete it for everyone, and what each of its copies gets.
 *
 * **The one place of the rules**: the interface offers Edit and "Delete
 * for everyone" from editRefusal()/deleteRefusal(), Core refuses with the
 * same answers (so the console and any later caller meet the same rule),
 * and treatmentOf() tells Core, copy by copy, whether to rewrite or
 * withdraw it in the outbox, send the change now, hold it, or do nothing.
 *
 * **What nobody has received is not a record**: while no copy may have
 * reached anyone, a deletion withdraws them all with no window, and an
 * edit rewrites the queued copies after the window too, with no "edited"
 * mark (needsEditStamp() false). Once one copy may have arrived the
 * windows of MessageChangeConfig apply, counted from the message's
 * creation on the sender's own clock -- an edit never extends them. A
 * window of 0 turns the change off entirely.
 *
 * **"May have arrived" is cautious**: a copy that reached a socket (Sent)
 * without an acknowledgment yet may be stored on the other side, and so
 * may one that left before this run started (the restart put it back to
 * Pending in memory, its row still says Sent) -- such a copy is treated as
 * received, and its change is held until its acknowledgment, never sent
 * ahead of the message it changes.
 */
class SmartMessageChange
{
public:
  /**
   * @enum Refusal
   * @brief Why a change is refused. Explicit values, only ever appended: the console names them.
   */
  enum class Refusal : quint8
  {
    None = 0,           /**< Allowed. */
    NotFound = 1,       /**< No such message here. */
    NotOwn = 2,         /**< Only the sender changes a message. */
    NotChangeable = 3,  /**< This kind of message cannot be changed so: an attachment, a forward, an invitation, a system line... */
    AlreadyDeleted = 4, /**< Deleted for everyone already. */
    TurnedOff = 5,      /**< The administrator set this window to 0. */
    TooLate = 6,        /**< Past the window, and a copy may have arrived. */
    EmptyText = 7,      /**< An edit to nothing: delete the message instead. */
    TooLong = 8,        /**< The new text is over the chat's limit. */
    Unchanged = 9,      /**< The new text is the current one. */
    NumRefusals
  };

  /**
   * @enum Treatment
   * @brief What one copy of the message gets for a change.
   */
  enum class Treatment
  {
    Rewrite,  /**< An edit of a copy still queued: the queued message is replaced by the edited one, nothing else is sent. */
    Withdraw, /**< A deletion of a copy still queued: it never leaves. */
    Hold,     /**< The copy may have arrived but is not acknowledged: the change is owed, sent once it is. */
    SendNow,  /**< The copy is acknowledged: the change is owed and sent now. */
    Nothing   /**< The copy failed: there is nothing to change on that side. */
  };

  /** @brief True for a message the sender may edit at all: own text, no attachment, not forwarded, not an invitation, an answer, a poll, an automatic reply or a system line, not deleted. */
  [[nodiscard]] static bool isEditableKind( const ChatMessage& message ) noexcept;

  /** @brief True for a message the sender may delete for everyone at all: own, not an invitation or its answer (they have their own withdrawal), not a system line, not deleted. */
  [[nodiscard]] static bool isDeletableKind( const ChatMessage& message ) noexcept;

  /**
   * @brief Whether any copy of an own message may be stored on the other side by now.
   * @param message The message, its receipts as fresh as Core knows them.
   * @param left_before_start Its recipients whose copy had reached a socket before this run started.
   * @return True when one recipient is Sent, Delivered or Read, or among left_before_start.
   */
  [[nodiscard]] static bool mayHaveArrived( const ChatMessage& message, const VNumberSet& left_before_start );

  /**
   * @brief Why editing message to new_text is refused, or Refusal::None.
   * @param message The stored message.
   * @param new_text The text wanted.
   * @param now The sender's clock now.
   * @param config The windows.
   * @param may_have_arrived mayHaveArrived()'s answer for message.
   * @param max_room_text_bytes What a message to the room may hold now: Core::maxDefaultChatTextBytes().
   */
  [[nodiscard]] static Refusal editRefusal( const ChatMessage& message, const QString& new_text, const QDateTime& now, const MessageChangeConfig& config, bool may_have_arrived,
                                            int max_room_text_bytes );

  /** @brief The edit's own checks without a text yet: what the interface asks before it offers Edit. */
  [[nodiscard]] static Refusal editRefusal( const ChatMessage& message, const QDateTime& now, const MessageChangeConfig& config, bool may_have_arrived );

  /**
   * @brief Why deleting message for everyone is refused, or Refusal::None.
   * @param message The stored message.
   * @param now The sender's clock now.
   * @param config The windows.
   * @param may_have_arrived mayHaveArrived()'s answer for message.
   */
  [[nodiscard]] static Refusal deleteRefusal( const ChatMessage& message, const QDateTime& now, const MessageChangeConfig& config, bool may_have_arrived );

  /** @brief True when an edit carries a stamp ("edited"): only once a copy may have arrived -- otherwise nobody saw the old text. */
  [[nodiscard]] static bool needsEditStamp( bool may_have_arrived ) noexcept;

  /**
   * @brief What one copy gets for a change.
   * @param state The copy's receipt.
   * @param left_before_start True when it had reached a socket before this run started.
   * @param is_delete True for a deletion, false for an edit.
   */
  [[nodiscard]] static Treatment treatmentOf( ChatMessage::ReceiptState state, bool left_before_start, bool is_delete ) noexcept;

  /** @brief The refusal as the console says it: `notFound`, `notOwn`, `notChangeable`, `alreadyDeleted`, `turnedOff`, `tooLate`, `emptyText`, `tooLong`, `unchanged`; empty for None. */
  [[nodiscard]] static QString refusalWord( Refusal refusal );
};

Q_DECLARE_METATYPE( SmartMessageChange::Refusal )

#endif // MM_SMARTMESSAGECHANGE_H
