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

#ifndef MM_CHATMESSAGEREACTION_H
#define MM_CHATMESSAGEREACTION_H

#include "CoreTypes.h"
#include "VNumberSet.h"

#include <QChar>
#include <QDateTime>
#include <QMetaType>
#include <QString>


/**
 * @struct ChatMessageReaction
 * @brief One user's emoji reaction to one ChatMessage.
 *
 * A plain data holder stored inside ChatMessage's own per-reactor hash:
 * exactly one entry per reactor per message (WhatsApp's rule -- a second
 * reaction from the same user replaces the first, the same emoji again
 * removes it). Persisted in the message's own JSON payload, never carried
 * by ChatMessagePayload on the wire: a reaction travels as its own
 * Message::Type::ChatMessageReaction (see ChatMessageReactionPayload).
 *
 * **pendingRecipientIds is only ever meaningful on the ID_LOCAL_USER
 * entry**: it is the sender-side "who still has to be told" bookkeeping
 * that lets a reaction queued for an offline peer survive a restart (a
 * guarantee the message's own pending recipients already have, extended
 * to reactions) -- persisted with the message, drained by Core as each
 * recipient's copy actually reaches a transport socket. Always empty on
 * a remote reactor's entry.
 */
struct ChatMessageReaction
{
  /** @brief Upper bound, in UTF-16 code units, for an emoji accepted from the wire or the UI -- generous enough for any skin-tone/ZWJ sequence, tight enough to reject a smuggled sentence. */
  static constexpr int c_maxEmojiLength = 16;

  VNumber reactorId{ ID_INVALID };
  QString emoji;
  QDateTime timestamp;
  VNumberSet pendingRecipientIds;

  /** @brief Checks whether this entry describes a real reaction (a valid reactor and a non-empty emoji). */
  [[nodiscard]] inline bool isValid() const noexcept { return reactorId != ID_INVALID && !emoji.isEmpty(); }

  /**
   * @brief Sanity-checks an emoji string coming from an untrusted source (the wire, the console).
   *
   * **Deliberately not an emoji-table lookup**: Unicode keeps adding
   * emoji and a build must never reject a reaction merely because it
   * predates that glyph -- the peer's own font renders it or shows a
   * tofu box, either way harmless. What this guards against is abuse of
   * the field as a text channel: an empty string, anything longer than
   * c_maxEmojiLength, or any whitespace/control character is refused.
   * @param emoji The candidate reaction string.
   * @return True if the string is acceptable as a reaction.
   */
  [[nodiscard]] static bool isValidEmoji( const QString& emoji ) noexcept
  {
    if( emoji.isEmpty() || emoji.size() > c_maxEmojiLength )
      return false;

    for( const QChar ch : emoji )
    {
      if( ch.isSpace() || ( ch.category() == QChar::Other_Control ) )
        return false;
    }
    return true;
  }
};

Q_DECLARE_METATYPE( ChatMessageReaction )

#endif // MM_CHATMESSAGEREACTION_H
