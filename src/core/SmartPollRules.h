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

#ifndef MM_SMARTPOLLRULES_H
#define MM_SMARTPOLLRULES_H

#include "ChatMessage.h"
#include "CoreTypes.h"
#include "VNumberSet.h"

class ChatFactsSource;

#include <QList>
#include <QMetaType>
#include <QString>
#include <QStringList>

/**
 * @class SmartPollRules
 * @brief Decides whether the local user may create a poll in a chat, vote on one, or close one, and whether a received vote counts.
 *
 * **The one place of the rules**, as SmartMessageChange is for edits:
 * Core refuses with these answers, the console reports their words and
 * the interface offers its controls from them, so nobody meets two rules.
 *
 * **The limits are the author's**: a question of c_maxQuestionLength
 * visible characters, from c_minAnswers to c_maxAnswers answers of
 * c_maxAnswerLength each, all different. A reader never checks them
 * again (ChatPollBlock keeps only what no poll could be): a later build
 * may widen them, and its polls must still show here.
 *
 * **Not in the room of whoever is online now**: a vote there would reach a
 * different set of people every minute.
 */
class SmartPollRules
{
public:
  /** @brief The longest question, in visible characters. */
  static constexpr int c_maxQuestionLength = 255;
  /** @brief The longest answer, in visible characters. */
  static constexpr int c_maxAnswerLength = 100;
  /** @brief The fewest answers a poll has. */
  static constexpr int c_minAnswers = 2;
  /** @brief The most answers a poll has. */
  static constexpr int c_maxAnswers = 12;

  /**
   * @enum Refusal
   * @brief Why a poll act is refused. Explicit values, only ever appended: the console names them.
   */
  enum class Refusal : quint8
  {
    None = 0,          /**< Allowed. */
    NotFound = 1,      /**< No such message here. */
    NotPoll = 2,       /**< The message is not a poll (or was deleted for everyone). */
    Closed = 3,        /**< The poll is closed: its result is final. */
    NotMember = 4,     /**< The voter is not in the poll's chat. */
    BadAnswer = 5,     /**< An answer index out of range, or more than one on a poll that allows one. */
    NotAuthor = 6,     /**< Only the poll's author closes it. */
    TooMany = 7,       /**< More than c_maxAnswers answers. */
    TooLong = 8,       /**< The question or an answer over its limit. */
    NotHere = 9,       /**< No poll in this chat: the room of whoever is online now, or no chat at all. */
    TooFew = 10,       /**< Fewer than c_minAnswers answers. */
    EmptyQuestion = 11, /**< No question. */
    SameAnswers = 12,  /**< Two answers read the same. */
    NumRefusals
  };

  /**
   * @brief The answers as a poll keeps them: each cleaned as a single line, the empty ones left out.
   *
   * What the creation screen's growing list sends always ends with an
   * empty field; nothing else is changed, so the author sees what was sent.
   */
  [[nodiscard]] static QStringList cleanAnswers( const QStringList& answers );

  /**
   * @brief Why creating a poll is refused, or Refusal::None.
   * @param chat_id The chat it would be sent to.
   * @param question The question, already trimmed by the caller or not.
   * @param answers The answers, as cleanAnswers() returns them.
   */
  [[nodiscard]] static Refusal createRefusal( VNumber chat_id, const QString& question, const QStringList& answers );

  /**
   * @brief Why a vote on message is refused, or Refusal::None -- the local user's own and a received one alike.
   * @param message The stored message.
   * @param is_participant True when the voter is in the message's chat.
   * @param answers The indexes chosen, normalized; empty takes the vote back.
   */
  [[nodiscard]] static Refusal voteRefusal( const ChatMessage& message, bool is_participant, const QList<quint8>& answers );

  /** @brief Why the local user may not close message, or Refusal::None: only its author, only while it is open. */
  [[nodiscard]] static Refusal closeRefusal( const ChatMessage& message );

  /**
   * @brief Who may vote on a poll now -- its **electorate**: who a vote is sent to (less the voter), whose votes count while it is open, who has not voted yet.
   *
   * **Who holds the poll and is still in the chat**: its author and the
   * holders it named, among the chat's participants now. A member who
   * joined after the poll holds nothing and is out of it; one who left or
   * was removed is out of it while away (her stored vote hidden, never
   * erased). A poll that names no holders (a build before them) has the
   * chat as it is now for its electorate.
   * @param participants The chat's participants now, the local user (ID_LOCAL_USER) included when in it, a BeeBEEP 5 peer left out by the caller (it reads the poll as text and never votes).
   * @param author_id The poll's author.
   * @param holder_ids The participants among the poll's holders, as the caller resolved them.
   * @param holders_known ChatPoll::holdersKnown().
   */
  [[nodiscard]] static VNumberSet electorate( const VNumberSet& participants, VNumber author_id, const VNumberSet& holder_ids, bool holders_known );

  /** @brief Whether user_id is in chat_id now, as a poll counts it: a custom group's member, or the local user and the peer of a private chat; never in BEEP. */
  [[nodiscard]] static bool isParticipant( VNumber chat_id, VNumber user_id, const ChatFactsSource& facts );

  /** @brief electorate() of the poll message, its participants and holders resolved from facts; empty for a message that is no poll. */
  [[nodiscard]] static VNumberSet electorateOf( const ChatMessage& message, const ChatFactsSource& facts );

  /** @brief message's poll counted among its electorate when its chat is known here, as stored otherwise. */
  [[nodiscard]] static ChatPoll countedPoll( const ChatMessage& message, const ChatFactsSource& facts );

  /** @brief The refusal as the console says it: `notFound`, `notPoll`, `closed`, `notMember`, `badAnswer`, `notAuthor`, `tooMany`, `tooLong`, `notHere`, `tooFew`, `emptyQuestion`, `sameAnswers`; empty for None. */
  [[nodiscard]] static QString refusalWord( Refusal refusal );
};

Q_DECLARE_METATYPE( SmartPollRules::Refusal )

#endif // MM_SMARTPOLLRULES_H
