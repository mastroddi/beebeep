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

#ifndef MM_KEEPMESSAGESHOLD_H
#define MM_KEEPMESSAGESHOLD_H

#include "CoreTypes.h"

#include <QHash>
#include <QList>

class QSettings;

/**
 * @class KeepMessagesHold
 * @brief The first day of use after a restore, when the rules on how long the messages are kept delete nothing.
 *
 * The rules come back with the backup: without a hold the next start would
 * delete what was just restored, before the person could read it or change
 * the rule.
 *
 * **A choice confirmed that same day counts at once**, and it alone: the
 * person was told how many messages go. The general rule frees the chats
 * that follow it, never one whose own rule came back with the backup; a
 * chat's choice frees that chat. **The last choice decides**: one nobody was
 * asked about may hold again what an earlier one had freed.
 *
 * Kept in `[Cleanup]`, so that a second start on that day knows it all; gone
 * with the day, and begun anew by a new restore.
 */
class KeepMessagesHold
{
public:
  KeepMessagesHold() = default;

  /** @brief A restore has put messages back: the hold begins, its day the next start's. */
  static void beginAfterRestore( QSettings& settings );

  void load( const QSettings& settings );
  /** @brief Writes the hold down, or forgets it once it is over. */
  void save( QSettings& settings ) const;

  /** @return True from a restore to the end of its day. */
  [[nodiscard]] bool isActive() const noexcept { return m_day != 0; }

  /**
   * @brief Gives the hold its day, this one, or ends it once that day is past; to call after the day is counted.
   * @return True when it changed: to be saved.
   */
  bool noteToday( int active_day );

  /** @brief Whether the general rule may delete on an active day. */
  [[nodiscard]] bool mayGeneralRuleDelete( int active_day ) const noexcept;
  /** @brief Whether a rule nobody here chose, the administrator's, may: no choice of the person's frees it. */
  [[nodiscard]] bool mayAnyRuleDelete( int active_day ) const noexcept;
  /**
   * @brief Whether the rule in force for a chat may.
   * @param chat_id The chat.
   * @param has_own_rule False when the chat follows the general one.
   * @param active_day The active day asked about.
   */
  [[nodiscard]] bool mayChatRuleDelete( VNumber chat_id, bool has_own_rule, int active_day ) const noexcept;

  /** @brief The chats whose answer is not the one of the rule they follow. */
  [[nodiscard]] QList<VNumber> chatsApart() const { return m_mayDeleteByChatId.keys(); }

  /**
   * @brief The person chose a general rule.
   * @param is_free True when it may delete on this day already, for every chat that follows it.
   * @param chats_with_own_rule The chats it never touches.
   */
  void noteGeneralChoice( bool is_free, const QList<VNumber>& chats_with_own_rule );
  /** @brief The same for a chat alone. */
  void noteChatChoice( VNumber chat_id, bool is_free );
  /** @brief A chat's messages move into another: the two stay held unless both were free. */
  void noteChatsMerged( VNumber from_chat_id, bool from_had_own_rule, VNumber to_chat_id, bool to_had_own_rule );

private:
  [[nodiscard]] bool isFree( VNumber chat_id, bool has_own_rule ) const noexcept;

  int m_day{ 0 }; /**< The held active day; c_fromTheNextStart until a start has counted it; 0 when nothing is held. */
  bool m_generalRuleIsFree{ false };
  QHash<VNumber, bool> m_mayDeleteByChatId; /**< Where a chat's answer is its own: freed by a choice, or held by one nobody was asked about. */
};

#endif // MM_KEEPMESSAGESHOLD_H
