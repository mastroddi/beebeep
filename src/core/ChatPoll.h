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

#ifndef MM_CHATPOLL_H
#define MM_CHATPOLL_H

#include "ChatPollElector.h"
#include "ChatPollVote.h"
#include "CoreTypes.h"
#include "VNumberSet.h"

#include <QDateTime>
#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QMetaType>
#include <QStringList>
#include <QUuid>

/**
 * @class ChatPoll
 * @brief The poll a ChatMessage carries: its answers, whether more than one may be chosen, the votes, and the closing once its author closed it.
 *
 * **The block's presence is the message's kind** (ChatMessage::isPoll()),
 * as for an invitation: the question is the message's own text, so
 * whatever cannot draw the block -- the chat list's preview, the search,
 * a reply's quote, the notification -- still reads the question.
 *
 * **The votes are last writer wins per voter** (setVote()), as reactions
 * are, until the poll is closed: close() then replaces them with the
 * author's own count, which every copy takes as final, so two copies that
 * saw a vote and the close in different orders end with the same result
 * and no clock decides anything.
 *
 * **Its holders are who it was sent to**, as uuids, written by its author
 * (setHolders()): with them every copy knows the poll's electorate --
 * its author and its holders still in the chat -- so a vote goes only to
 * who holds the poll, and a member who joined later neither gets one nor
 * counts. A poll from a build that did not write them has none
 * (holdersKnown() false): its electorate is the chat as it is now.
 *
 * **Closed, it keeps its record** (setRecord()): each voter's name as it
 * was (ChatPollVote::name) and who could vote and did not, by uuid and
 * name -- written by the author's closing, so a result stays as it was
 * whoever renames, leaves or is erased later. A poll closed before the
 * record has none (recordKnown() false) and reads its names live.
 *
 * Persisted in the message's JSON ("poll"): the answers, the switch, the
 * holders, the votes and the closing, with its record. The local user's own vote still owed to someone
 * is not part of it -- it has outbox rows of its own.
 */
class ChatPoll
{
public:
  /** @brief Constructs an empty, invalid poll. */
  ChatPoll() = default;

  /** @brief True for a poll with at least two answers. */
  [[nodiscard]] inline bool isValid() const noexcept;

  /** @brief The answers, in the order the author wrote them; a vote names them by index. */
  [[nodiscard]] inline const QStringList& answers() const noexcept;
  /** @brief Sets answers(). */
  inline void setAnswers( const QStringList& answers );

  /** @brief True when a voter may choose more than one answer. */
  [[nodiscard]] inline bool multipleAnswers() const noexcept;
  /** @brief Sets multipleAnswers(). */
  inline void setMultipleAnswers( bool multiple_answers ) noexcept;

  /** @brief Who the author sent the poll to, as uuids, the author never among them; empty when holdersKnown() is false. */
  [[nodiscard]] inline const QList<QUuid>& holderUuids() const noexcept;
  /** @brief True when the poll names its holders: written by a build that knows them, even an empty list. */
  [[nodiscard]] inline bool holdersKnown() const noexcept;
  /** @brief Sets holderUuids() and makes holdersKnown() true. */
  inline void setHolders( const QList<QUuid>& holder_uuids );

  /** @brief When its author closed the poll, on the author's clock; invalid while it is open. Shown, never compared but with another of the author's stamps. */
  [[nodiscard]] inline const QDateTime& closedAt() const noexcept;
  /** @brief True once the author closed the poll: no vote changes it any more. */
  [[nodiscard]] inline bool isClosed() const noexcept;

  /**
   * @brief Sets (or replaces) voter_id's vote, last writer wins on timestamp.
   *
   * **Deliberately ignores an older write**, as ChatMessage::setReaction():
   * two votes of one voter can arrive out of order (a direct link and a
   * relay hop). An equal stamp with other answers still applies. Never
   * after the close: the closing's count is the final one.
   * @param voter_id The voter, as a local VNumber.
   * @param answers The indexes chosen, normalized (see normalizedAnswers()); empty takes the vote back. Not validated here: SmartPollRules does that.
   * @param timestamp The vote's stamp.
   * @return True when the stored state changed.
   */
  bool setVote( VNumber voter_id, const QList<quint8>& answers, const QDateTime& timestamp );

  /** @brief voter_id's vote; an invalid one when they never voted. */
  [[nodiscard]] ChatPollVote vote( VNumber voter_id ) const;

  /** @brief Every vote, keyed by voter, those taken back included. */
  [[nodiscard]] inline const QHash<VNumber, ChatPollVote>& votes() const noexcept;

  /**
   * @brief Sets who still has to acknowledge voter_id's own vote -- see ChatPollVote::pendingRecipientIds.
   * @return True when the voter had a vote to set it on.
   */
  bool setVotePendingRecipients( VNumber voter_id, const VNumberSet& pending_recipient_ids );

  /**
   * @brief Closes the poll with its author's count: the votes become final_votes, whatever this copy held.
   * @param closed_at The closing's stamp, on the author's clock.
   * @param final_votes The author's count, voter by voter; nothing owed is kept.
   */
  void close( const QDateTime& closed_at, const QHash<VNumber, ChatPollVote>& final_votes );

  /**
   * @brief The poll as it counts among electorate: while open, only the votes of its members; once closed, whole.
   *
   * **Derived, never erased**: a member out of the chat keeps a stored
   * vote, which counts again if she comes back. A closed poll is the
   * author's count, final whoever left since.
   * @param electorate Who may vote on it now (Core::pollElectorate()).
   */
  [[nodiscard]] ChatPoll countedAmong( const VNumberSet& electorate ) const;

  /** @brief True when the closed poll carries its record: the voters' names and absentees() as they were at the closing. */
  [[nodiscard]] inline bool recordKnown() const noexcept;
  /** @brief Who could vote when the poll was closed and did not, by uuid and name; empty while open or with no record. */
  [[nodiscard]] inline const QList<ChatPollElector>& absentees() const noexcept;
  /**
   * @brief Sets the closed poll's record of who did not vote and makes recordKnown() true -- the voters' names ride their votes (close()).
   * @param absentees Who could vote and did not, at the closing.
   */
  void setRecord( const QList<ChatPollElector>& absentees );

  /** @brief How many voters chose each answer, index by index. */
  [[nodiscard]] QList<int> counts() const;

  /** @brief How many voters chose at least one answer. */
  [[nodiscard]] int voterCount() const;

  /** @brief Who chose answer_index, ordered by when they voted (earliest first). */
  [[nodiscard]] QList<VNumber> votersOf( int answer_index ) const;

  /** @brief The sign a poll's one line starts with wherever the card cannot be drawn: the chat list, a notification, a quote, the text a BeeBEEP 5 reads (U+1F4CA, a bar chart). */
  [[nodiscard]] static QString sign();

  /**
   * @brief The poll as plain text: the sign and the question, then each answer numbered on its own line.
   *
   * What a reader with no card reads -- a BeeBEEP 5 through the bridge --
   * so it can answer in words. No translated word in it: numbers only.
   */
  [[nodiscard]] static QString asText( const QString& question, const QStringList& answers );

  /** @brief answers sorted ascending with repeats removed: the one form a vote is kept and compared in. */
  [[nodiscard]] static QList<quint8> normalizedAnswers( const QList<quint8>& answers );

  /** @brief The poll as a ChatMessage's JSON row keeps it ("answers", "multiple", "holders" when known, "closedAt" in epoch ms when closed, "votes" each with its "name" once closed, "notVoted" with the record). */
  [[nodiscard]] QJsonObject toJsonObject() const;

  /** @brief A poll from toJsonObject()'s shape; a vote naming an answer out of range is dropped. */
  [[nodiscard]] static ChatPoll fromJsonObject( const QJsonObject& json );

  [[nodiscard]] bool operator==( const ChatPoll& other ) const;

private:
  QStringList m_answers;
  bool m_multipleAnswers = false;
  QList<QUuid> m_holderUuids;
  bool m_holdersKnown = false;
  QDateTime m_closedAt;
  QHash<VNumber, ChatPollVote> m_votes;
  QList<ChatPollElector> m_absentees;
  bool m_recordKnown = false;
};

// Inline Functions

inline bool ChatPoll::isValid() const noexcept { return m_answers.size() >= 2; }
inline const QStringList& ChatPoll::answers() const noexcept { return m_answers; }
inline void ChatPoll::setAnswers( const QStringList& answers ) { m_answers = answers; }
inline bool ChatPoll::multipleAnswers() const noexcept { return m_multipleAnswers; }
inline void ChatPoll::setMultipleAnswers( bool multiple_answers ) noexcept { m_multipleAnswers = multiple_answers; }
inline const QList<QUuid>& ChatPoll::holderUuids() const noexcept { return m_holderUuids; }
inline bool ChatPoll::holdersKnown() const noexcept { return m_holdersKnown; }
inline void ChatPoll::setHolders( const QList<QUuid>& holder_uuids ) { m_holderUuids = holder_uuids; m_holdersKnown = true; }
inline const QDateTime& ChatPoll::closedAt() const noexcept { return m_closedAt; }
inline bool ChatPoll::isClosed() const noexcept { return m_closedAt.isValid(); }
inline const QHash<VNumber, ChatPollVote>& ChatPoll::votes() const noexcept { return m_votes; }
inline bool ChatPoll::recordKnown() const noexcept { return m_recordKnown; }
inline const QList<ChatPollElector>& ChatPoll::absentees() const noexcept { return m_absentees; }

Q_DECLARE_METATYPE( ChatPoll )

#endif // MM_CHATPOLL_H
