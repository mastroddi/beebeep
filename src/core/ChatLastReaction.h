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

#ifndef MM_CHATLASTREACTION_H
#define MM_CHATLASTREACTION_H

#include "CoreTypes.h"

#include <QDateTime>
#include <QMetaType>
#include <QString>
#include <QUuid>


/**
 * @struct ChatLastReaction
 * @brief The most recent reaction made in one chat, as the chat list's own "last activity" candidate.
 *
 * A plain data holder kept per chat by Core (`m_lastReactionByChatId`),
 * read at startup by DatabaseInterface::loadLastReactionPerChat() -- the
 * reactions are rows of their own, so the newest per chat is one query,
 * no payload opened. ChatListModel compares its timestamp against the
 * chat's own last message: whichever is newer decides the preview line
 * ("<Name> reacted 👍") and the recency ordering.
 */
struct ChatLastReaction
{
  QUuid messageUuid;
  VNumber messageSenderId{ ID_INVALID };
  VNumber reactorId{ ID_INVALID };
  QString emoji;
  QDateTime timestamp;

  /** @brief Checks whether this record describes a real reaction (a message, a reactor and a non-empty emoji). */
  [[nodiscard]] inline bool isValid() const noexcept { return !messageUuid.isNull() && reactorId != ID_INVALID && !emoji.isEmpty(); }
};

Q_DECLARE_METATYPE( ChatLastReaction )

#endif // MM_CHATLASTREACTION_H
