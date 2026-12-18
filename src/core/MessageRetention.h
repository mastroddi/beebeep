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

#ifndef MM_MESSAGERETENTION_H
#define MM_MESSAGERETENTION_H

#include "CoreTypes.h"

#include <QDateTime>
#include <QString>

/**
 * @class MessageRetention
 * @brief Decides how long a message stays on this device: the rules, and what a message due by its rule is kept for all the same.
 *
 * **A rule says when a message is due** (dueBeforeMsecs()), from the later
 * of its own date and its arrival here: one that waited forty days in its
 * sender's queue is not deleted as it arrives.
 *
 * **judge() says whether a due message goes**, and it is the only place
 * that does: the number shown before a rule is chosen and the deletion
 * both come from it, so they can never differ. Never deleted: a message
 * not read, an own one still to be delivered, a starred one, the pinned
 * one, one whose file is moving now. **What is still pending** -- an act
 * owed to somebody, a file offered and not downloaded, an invitation not
 * answered, a poll open -- holds its message too, for a term of this
 * installation's active days from the day it was first found due, so that
 * nothing is held for ever.
 *
 * **Deliberately a decision and nothing else**: DatabaseMain reads the
 * facts and carries out the verdict, so the rules are tested without a
 * database.
 */
class MessageRetention
{
public:
  /** @brief How long the messages are kept. Explicit, append-only values. */
  enum class Rule : quint8
  {
    Forever    = 0, ///< Never deleted: the default.
    OneYear    = 1,
    SixMonths  = 2,
    OneMonth   = 3, ///< A calendar month, as the two above: on 31 March, since the last day of February.
    UntilClose = 4, ///< Until BeeBEEP closes, or its next start at the latest.
    NumRules   = 5  ///< Range check for an untrusted value; never a rule.
  };

  /** @brief When the rules are asked. */
  enum class Moment
  {
    Running, ///< While BeeBEEP runs: the rules with an age.
    Closed   ///< At a quit, or at the next start before anything is shown: UntilClose alone.
  };

  /** @brief What is known of a message its rule makes due. */
  struct Facts
  {
    bool isUnread{ false };            ///< Received and not read.
    bool isUndelivered{ false };       ///< An own one with a copy not delivered yet.
    bool isStarred{ false };
    bool isPinned{ false };
    bool isTransferRunning{ false };   ///< Its file is moving now.
    bool isActOwed{ false };           ///< An edit, a deletion for everyone, a reaction or a vote not acknowledged yet.
    bool isFileOffered{ false };       ///< Its file, offered or paused, is not downloaded.
    bool isInvitationOpen{ false };    ///< An invitation received, neither answered nor expired.
    bool isPollOpen{ false };
    int pendingSinceActiveDay{ 0 };    ///< The active day it was first found due and pending; 0 for not yet.
  };

  /** @brief What happens to a due message. */
  enum class Verdict
  {
    Delete,
    Keep,        ///< For one of the reasons that have no term.
    KeepPending, ///< Held by something still pending, its day known.
    StartPending ///< The same, found for the first time: its day is written down.
  };

  MessageRetention() = delete;

  /**
   * @brief The date before which a rule makes a message due.
   * @param rule The rule.
   * @param moment When it is asked.
   * @param now The present time.
   * @return Milliseconds since the epoch: a message both written and arrived before is due. c_nothingDue when none is, c_everythingDue when all are.
   */
  [[nodiscard]] static qint64 dueBeforeMsecs( Rule rule, Moment moment, const QDateTime& now );

  /**
   * @brief Judges one message already due.
   * @param facts What is known of it.
   * @param today_active_day Today's active day.
   * @param pending_term_active_days How many active days something pending holds it; 0 for ever.
   */
  [[nodiscard]] static Verdict judge( const Facts& facts, int today_active_day, int pending_term_active_days ) noexcept;

  /** @brief True when something still pending holds the message, whatever its term. */
  [[nodiscard]] static bool isPending( const Facts& facts ) noexcept;

  /** @brief The word a rule is saved with: "Forever", "1Year", "6Months", "1Month", "UntilClose". */
  [[nodiscard]] static QString wordOf( Rule rule );

  /**
   * @brief The rule a word names, upper and lower case alike.
   * @param word The word.
   * @param ok Optional; false for an unknown word.
   * @return The rule; **Forever for an unknown word**: an error never deletes.
   */
  [[nodiscard]] static Rule ruleFromWord( const QString& word, bool* ok = nullptr );

  /** @brief The rule as it counts here: UntilClose is Forever on a phone, which closes its apps by itself. */
  [[nodiscard]] static Rule effectiveRule( Rule rule, bool is_mobile ) noexcept;

  /** @brief Of two rules, the one that keeps the messages longer here: compared as effectiveRule() counts them, a when they are equal. */
  [[nodiscard]] static Rule longerOf( Rule a, Rule b, bool is_mobile ) noexcept;

  static constexpr qint64 c_nothingDue = 0;                ///< dueBeforeMsecs(): no message is.
  static constexpr qint64 c_everythingDue = Q_INT64_C( 9'223'372'036'854'775'807 ); ///< dueBeforeMsecs(): every message is, whatever its date.
};

#endif // MM_MESSAGERETENTION_H
