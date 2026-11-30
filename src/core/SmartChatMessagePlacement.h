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


#ifndef MM_SMARTCHATMESSAGEPLACEMENT_H
#define MM_SMARTCHATMESSAGEPLACEMENT_H

#include "CoreTypes.h"

#include <QDateTime>
#include <QHash>

/**
 * @class SmartChatMessagePlacement
 * @brief Decides which timestamp a chat message is stored, ordered and shown under on this machine.
 *
 * **No clock but this machine's own decides where a message goes**. A
 * chat ordered by the date each sender wrote into its message would
 * file the messages of a peer whose system clock is wrong -- a dead RTC
 * battery and no internet: 2019 -- years above everybody else's, on
 * every machine, and two minutes of ordinary skew between two PCs would
 * be enough to put an answer above its question.
 *
 * **The rule**: `placed = arrival - age`.
 * - `age` is the wire envelope's timestamp (the sender's clock when it
 *   transmitted) minus the payload's (the sender's clock when the
 *   message was written). Both come from **one** clock, so the
 *   difference is right even when that clock is wrong by years. A live
 *   message has age ~0 and lands at the bottom; one written two hours
 *   ago while its author was offline lands two hours ago, on every
 *   machine, so all of them converge on the same chat.
 * - `arrival` is this machine's clock, **never earlier than the newest
 *   message already in that chat + 1 ms**: on the machine whose own
 *   clock is wrong, what arrives now must not be filed above the history
 *   written while the clock was right.
 *
 * **Rejected: ordering by local arrival alone** (`ORDER BY id`): immune
 * to every clock, but after somebody's offline spell each machine would
 * show a different interleaving, and the real order would be lost.
 *
 * **An error in the age only ever makes a message look newer**, never
 * later than its arrival: a negative age counts as 0, and so does one
 * above maxPlausibleAgeDays() -- the one case that breaks the arithmetic
 * is the sender's clock jumping between writing and transmitting (2019,
 * then NTP, then send), which shows up as an age of years.
 *
 * No Core, no database, no clock of its own: `now` is always an
 * argument, so the whole rule is testable, and whatever later replaces
 * QDateTime::currentDateTimeUtc() plugs in at the call sites.
 */
class SmartChatMessagePlacement
{
public:
  /** An age above this many days is a clock that jumped, not a message that waited. A message really can wait months for a peer on holiday, hence a year. */
  static constexpr int c_defaultMaxPlausibleAgeDays = 365;

  explicit SmartChatMessagePlacement( int max_plausible_age_days = c_defaultMaxPlausibleAgeDays ) noexcept;

  SmartChatMessagePlacement( const SmartChatMessagePlacement& ) = delete;
  SmartChatMessagePlacement& operator=( const SmartChatMessagePlacement& ) = delete;
  SmartChatMessagePlacement( SmartChatMessagePlacement&& ) = delete;
  SmartChatMessagePlacement& operator=( SmartChatMessagePlacement&& ) = delete;

  [[nodiscard]] inline int maxPlausibleAgeDays() const noexcept;
  void setMaxPlausibleAgeDays( int days ) noexcept;

  /**
   * @brief Records that chat_id holds a message placed at placed_at -- from the database at startup, and for every message placed since.
   *
   * Only the newest per chat is kept: it is the floor of the next arrival.
   */
  void noteMessage( VNumber chat_id, const QDateTime& placed_at );

  /**
   * @brief Where a message this installation writes right now goes.
   * @return now, or the newest message already in chat_id + 1 ms if now is not past it. Already noted.
   */
  [[nodiscard]] QDateTime placeWritten( VNumber chat_id, const QDateTime& now );

  /**
   * @brief Where a message that just arrived goes.
   * @param chat_id The chat it belongs to, on this installation.
   * @param now This machine's clock at arrival.
   * @param transmitted_at The wire envelope's timestamp: the sender's clock when it transmitted.
   * @param written_at The payload's timestamp: the same clock when the message was written.
   * @return arrival - age, see the class comment. Already noted.
   */
  [[nodiscard]] QDateTime placeReceived( VNumber chat_id, const QDateTime& now, const QDateTime& transmitted_at, const QDateTime& written_at );

  /**
   * @brief When a change to a message (its sender's edit) is shown to have happened, on this machine's clock.
   *
   * **Information only, never an order**: the same "arrival less the age
   * the sender's one clock measured" as placeReceived(), but never noted --
   * the chat's order and the message's own place never move for it. Never
   * before floor (the message's own placed time: a change cannot precede
   * what it changes) and never after now.
   * @param now This machine's clock at arrival.
   * @param transmitted_at The wire envelope's timestamp: the sender's clock when it transmitted.
   * @param changed_at The change's own stamp, on the same clock.
   * @param floor The changed message's placed time; invalid for none.
   * @return now - age, raised to floor.
   */
  [[nodiscard]] QDateTime placeChange( const QDateTime& now, const QDateTime& transmitted_at, const QDateTime& changed_at, const QDateTime& floor ) const;

private:
  [[nodiscard]] QDateTime arrival( VNumber chat_id, const QDateTime& now ) const;
  [[nodiscard]] qint64 plausibleAgeMsecs( const QDateTime& transmitted_at, const QDateTime& written_at ) const noexcept;

  int m_maxPlausibleAgeDays;
  QHash<VNumber, qint64> m_newestMsecsByChatId;
};

inline int SmartChatMessagePlacement::maxPlausibleAgeDays() const noexcept { return m_maxPlausibleAgeDays; }

#endif // MM_SMARTCHATMESSAGEPLACEMENT_H
