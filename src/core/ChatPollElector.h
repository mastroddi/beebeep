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


#ifndef MM_CHATPOLLELECTOR_H
#define MM_CHATPOLLELECTOR_H

#include <QDataStream>
#include <QList>
#include <QMetaType>
#include <QString>
#include <QUuid>

/**
 * @struct ChatPollElector
 * @brief One person who could vote on a poll when its author closed it, by uuid, with the name they had then.
 *
 * **The closed poll's record**: the author's closing names every member
 * of the electorate -- each voter and each who did not vote -- so every
 * copy keeps the result as it was, a voter who renames or is erased later
 * included (ChatPoll::absentees(), ChatPollVote::name). Never a local
 * VNumber: Core translates at its boundary, and an elector nobody here
 * knows is never minted, only kept by name.
 */
struct ChatPollElector
{
  /** @brief The most electors one closing names: ChatPollBallot's own bound. */
  static constexpr int c_maxElectors = 4096;

  QUuid uuid;
  QString name; /**< The display name at the closing; cleaned as any name from a peer. */

  [[nodiscard]] bool operator==( const ChatPollElector& other ) const = default;

  /**
   * @brief Writes the record: a presence byte (known), then a quint16 count and each elector's uuid and name.
   *
   * **The presence byte keeps "not known" apart from "nobody"**: a poll
   * closed by a build before the record, sent again, names none.
   * @param stream A stream set to Qt_6_0, BigEndian.
   * @param known True when the record is known.
   * @param electors At most c_maxElectors are written; none when not known.
   */
  static void writeRecord( QDataStream& stream, bool known, const QList<ChatPollElector>& electors );

  /**
   * @brief Reads what writeRecord() wrote; an elector with a null uuid is skipped, every name cleaned (TextRules::cleanName()).
   * @param stream The stream, positioned at the presence byte.
   * @param known Set to the presence byte.
   * @param ok Set to false on a truncated stream or a count over c_maxElectors.
   * @return The electors read; empty when not known.
   */
  [[nodiscard]] static QList<ChatPollElector> readRecord( QDataStream& stream, bool* known, bool* ok );
};

Q_DECLARE_METATYPE( ChatPollElector )

#endif // MM_CHATPOLLELECTOR_H
