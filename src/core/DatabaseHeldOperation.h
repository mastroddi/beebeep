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

#ifndef MM_DATABASEHELDOPERATION_H
#define MM_DATABASEHELDOPERATION_H

#include "ChatMessage.h"
#include "ChatPollElector.h"
#include "CoreTypes.h"
#include "VNumberSet.h"

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QString>
#include <QUuid>

/**
 * @struct DatabaseHeldOperation
 * @brief One change to a stored message, held in memory while the disk is too full to write -- replayed in order once it can.
 *
 * A plain record of what the operation was asked to do: DatabaseMain both
 * runs it and, while writes are held, keeps it in a list and runs it
 * later. **Only for a message already on disk**: an operation on a message
 * itself still held in memory changes the held copy instead, and never
 * becomes one of these. In memory only, so its kinds carry no numbers.
 */
struct DatabaseHeldOperation
{
  enum class Kind
  {
    MarkMessagesRead,   /**< messageUuids read by the local user at `at`. */
    SetReceiptState,    /**< messageUuids' first, its copy for recipientId: `state` at `at`, in chat groupId. */
    MarkReadBy,         /**< recipientId read our messages of chat groupId: messageUuids, or every one when empty. */
    WithdrawRecipients, /**< messageUuids' first loses recipientIds. */
    SetReaction,        /**< messageUuids' first: recipientId (the reactor) reacted `emoji` at `at`. */
    RemoveReaction,     /**< messageUuids' first: recipientId's reaction removed. */
    SetReactionPending, /**< messageUuids' first: the local reaction (or its removal, `flag`) still owed to recipientIds, from `activeDay` when `startsWaiting`. */
    SetStarred,         /**< messageUuids' first: starred when `flag`. */
    SetVoicePlayed,     /**< messageUuids' first: the voice note was played. */
    SetCallLength,      /**< messageUuids' first: the call its ringing invitation started is `lengthMsecs` (-1 started, else its length; never lowered). */
    EditMessageText,    /**< messageUuids' first: its sender's edit -- `text`, `mentions`, mentions the local user when `flag`, stamped `at`, shown at `shownAt`. */
    MarkDeleted,        /**< messageUuids' first: deleted for everyone at `at`, in chat groupId. */
    SetChangePending,   /**< messageUuids' first: its latest edit or deletion still owed to recipientIds, from `activeDay` when `startsWaiting`. */
    SetPollVote,        /**< messageUuids' first: recipientId (the voter) voted `answers` at `at` on its poll. */
    SetPollVotePending, /**< messageUuids' first: the local vote on its poll still owed to recipientIds, from `activeDay` when `startsWaiting`. */
    ClosePoll,          /**< messageUuids' first: its poll closed at `at` with `votes` as the final count and, when `flag`, its record's `absentees`. */
    SetConvertedVoice   /**< messageUuids' first: its voice note is now `attachment`'s audio (ChatMessageAttachment::takeConvertedVoice()). */
  };

  Kind kind{ Kind::SetStarred };
  QList<QUuid> messageUuids;
  VNumber groupId{ ID_INVALID };
  VNumber recipientId{ ID_INVALID };
  VNumberSet recipientIds;
  ChatMessage::ReceiptState state{ ChatMessage::ReceiptState::Pending };
  QDateTime at;
  QDateTime shownAt; /**< EditMessageText, MarkDeleted: the change's time on this installation's clock. */
  QString emoji;
  QString text;
  QList<ChatMention> mentions;
  QList<quint8> answers;               /**< SetPollVote: the indexes chosen. */
  QHash<VNumber, ChatPollVote> votes;  /**< ClosePoll: the final count, each vote with its name in the record. */
  QList<ChatPollElector> absentees;    /**< ClosePoll: who could vote and did not, when `flag` (the record known). */
  ChatMessageAttachment attachment;    /**< SetConvertedVoice: the converted note's name, type, size, waveform and length. */
  bool flag{ false };
  qint64 lengthMsecs{ 0 };    /**< SetCallLength: the call's length. */
  int activeDay{ 0 };         /**< SetReactionPending, SetChangePending, SetPollVotePending: the day a row starts waiting on (0: stamped by the next sweep). */
  bool startsWaiting{ false }; /**< SetReactionPending, SetChangePending, SetPollVotePending: a new act, every row's wait starts at activeDay; otherwise a kept row keeps its day. */
};

#endif // MM_DATABASEHELDOPERATION_H
