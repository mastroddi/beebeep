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

#ifndef MM_CHATMENTION_H
#define MM_CHATMENTION_H

#include <QMetaType>
#include <QString>
#include <QUuid>

/**
 * @struct ChatMention
 * @brief One "@Name" in a group message's text: who it calls, and where the text spells it.
 *
 * Plain data holder (bare fields). **Deliberately a range, not a name**:
 * the receiver highlights exactly what the sender's composer inserted, even
 * if the person has changed name since, and never guesses which of two
 * people with one name was meant -- the sender decided that once
 * (ChatMentionScanner) and the uuid says it. The text itself keeps "@Name"
 * for every reader, the 5.x client through the bridge included.
 *
 * start and length count UTF-16 code units, QString's own index, so an
 * emoji before the "@" counts two.
 */
struct ChatMention
{
  /** At most this many mentions are kept from one message: the rest are read and dropped (ChatMessagePayload::fromByteArray()). */
  static constexpr int c_maxMentions = 64;

  QUuid userUuid; // the mentioned user's uuid; null = everyone in the group ("@all")
  quint32 start{ 0 }; // the "@" in the text
  quint32 length{ 0 }; // "@Name", in the same units

  /** @brief Whether this mention calls everyone in the group ("@all"). */
  [[nodiscard]] bool isEveryone() const noexcept { return userUuid.isNull(); }

  /**
   * @brief Whether the range lies inside text and starts with its "@" -- what a receiver checks of a peer's mention before keeping it.
   * @param text The message's text.
   */
  [[nodiscard]] bool fitsText( const QString& text ) const noexcept
  {
    return length >= 2 && static_cast<quint64>( start ) + length <= static_cast<quint64>( text.size() ) && text.at( start ) == QLatin1Char( '@' );
  }

  [[nodiscard]] bool operator==( const ChatMention& other ) const noexcept = default;
};

Q_DECLARE_METATYPE( ChatMention )

#endif // MM_CHATMENTION_H
